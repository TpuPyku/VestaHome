// OBD-II through a Bluetooth ELM327 adapter (obd.h). BTCELegacy.dll's own IOCTLs (Ghidra 2026-10-20 on its
// COM_IOControl): 0x1B0324 connect as a client, 0x1B0328 disconnect, 0x1B032C its state (1 idle, 5-8 connecting /
// connected). The client connection takes the address from \Drivers\BT\XCBTSER1 "BtAddress" (xBtProt.dll's
// WRF_ConnectToASerialProfile reads it there). When the stack's SDP search fails, RFCOMM channel 1 straight (btrf.h).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>
#include "obd.h"
#include "btrf.h"
#include "obdtcp.h"
#include "obdtake.h"
#include "obdmon.h"
#include "vobdgw.h"

#ifdef UNDER_CE
static const REGSAM kRegRead = 0, kRegAll = 0;
#else
static const REGSAM kRegRead = KEY_READ, kRegAll = KEY_ALL_ACCESS;
#endif

enum { IOCTL_BT_CONNECT = 0x1B0324, IOCTL_BT_DISCONNECT = 0x1B0328, IOCTL_BT_STATE = 0x1B032C };

static CRITICAL_SECTION s_cs;
static ObdInfo        s_info;            // published (under s_cs)
static HWND           s_notify;
static UINT           s_msg;
static ObdLogFn       s_log;
static HANDLE         s_thread;
static volatile bool  s_stop;
static char           s_devAddr[24];     // Bluetooth's "A4:E2:87:98:D6:9F" or a Wi-Fi adapter's (obdtcp.h)
static volatile int   s_dtcWant;         // 1 read the trouble codes, 2 clear them (the thread does it)
static ObdSppAddrFn   s_sppAddr;
static bool           s_rf;              // the adapter on the direct RFCOMM channel, not the stack's serial port
static bool           s_tcp;             // the adapter on Wi-Fi: its socket (obdtcp.h)
static int            s_quiet;           // the empty answers in a row (obdtake.h ObdQuiet; the session starts it at 0)
static volatile LONG  s_monWant = -1;    // the CAN ID to listen to (ObdMonStart), -1 none
static wchar_t        s_monPath[MAX_PATH];
static DWORD          s_monT0;

static void Changed()
{
    if (s_notify)
        PostMessage(s_notify, s_msg, 0, 0);
}

// A step: into the screen's lines and the log
static void Say(const wchar_t* fmt, ...)
{
    wchar_t s[256];   // whole in the log (HU 2026-10-29: cut at 96, the state after the IOCTL lost), the screen's 96
    va_list a;
    va_start(a, fmt);
    _vsnwprintf(s, 256, fmt, a);
    va_end(a);
    s[255] = 0;
    EnterCriticalSection(&s_cs);
    memmove(s_info.lines[0], s_info.lines[1], sizeof(s_info.lines[0]) * (kObdLines - 1));
    wcsncpy(s_info.lines[kObdLines - 1], s, 95);
    s_info.lines[kObdLines - 1][95] = 0;
    LeaveCriticalSection(&s_cs);
    if (s_log)
        s_log(L"obd: %s", s);
    Changed();
}

static void SetState(int st)
{
    EnterCriticalSection(&s_cs);
    s_info.state = st;
    LeaveCriticalSection(&s_cs);
    Changed();
}

// The port of \Drivers\BT\XCBTSER2: its name from Drivers\Active, else the names it may have
static HANDLE OpenPort(wchar_t* used, int cap)
{
    wchar_t names[3][40];
    int n = 0;
    HKEY act;
    if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, L"Drivers\\Active", 0, kRegRead, &act) == ERROR_SUCCESS) {
        for (DWORD i = 0; n == 0; i++) {
            wchar_t sub[32];
            DWORD len = 32;
            if (RegEnumKeyEx(act, i, sub, &len, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
                break;
            HKEY k;
            if (RegOpenKeyEx(act, sub, 0, kRegRead, &k) != ERROR_SUCCESS)
                continue;
            wchar_t key[128], name[40];
            DWORD t, cb = sizeof(key) - sizeof(wchar_t);
            memset(key, 0, sizeof(key));
            if (RegQueryValueEx(k, L"Key", NULL, &t, (BYTE*)key, &cb) == ERROR_SUCCESS && wcsstr(key, L"XCBTSER2")) {
                memset(name, 0, sizeof(name));
                cb = sizeof(name) - sizeof(wchar_t);
                if (RegQueryValueEx(k, L"Name", NULL, &t, (BYTE*)name, &cb) == ERROR_SUCCESS && name[0])
                    wcscpy(names[n++], name);
            }
            RegCloseKey(k);
        }
        RegCloseKey(act);
    }
    wcscpy(names[n++], L"\\$device\\COM12");
    wcscpy(names[n++], L"COM12:");
    for (int i = 0; i < n; i++) {
        HANDLE h = CreateFile(names[i], GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) {
            wcsncpy(used, names[i], cap - 1);
            used[cap - 1] = 0;
            return h;
        }
        Say(L"порт %s — ошибка %lu", names[i], GetLastError());
    }
    return INVALID_HANDLE_VALUE;
}

static DWORD PortState(HANDLE h)
{
    DWORD st = 0, got = 0;
    if (!DeviceIoControl(h, IOCTL_BT_STATE, NULL, 0, &st, sizeof(st), &got, NULL))
        return 0xFFFFFFFF;
    return st;
}

// The link let go and the stack left to settle (the user 2026-11-03: Bluetooth hung after an OBD try - the port
// was closed at once after a refused connect, the stack's link / SDP query maybe still under way): the disconnect
// asked, then up to 5 s for the port to be idle (1) again.
static void PortRelease(HANDLE h)
{
    DWORD got = 0, t0 = GetTickCount(), st = 0;
    DeviceIoControl(h, IOCTL_BT_DISCONNECT, NULL, 0, NULL, 0, &got, NULL);
    while ((st = PortState(h)) != 1 && st != 0xFFFFFFFF && GetTickCount() - t0 < 5000)
        Sleep(200);
    Say(L"порт отпущен: состояние %ld за %lu мс", (long)st, GetTickCount() - t0);
}

// The adapter's bytes: the serial port (its read timeouts 300 ms), the direct channel (s_rf) or Wi-Fi's socket (s_tcp)
static bool LinkWrite(HANDLE h, const char* p, int n)
{
    DWORD w = 0;
    return s_tcp ? ObdTcpWrite(p, n) : s_rf ? BtRfWrite(p, n) : WriteFile(h, p, n, &w, NULL) && (int)w == n;
}

static bool LinkRead(HANDLE h, char* b, int cap, DWORD* got)
{
    if (!s_rf && !s_tcp)
        return ReadFile(h, b, cap, got, NULL) != 0;
    int n = s_tcp ? ObdTcpRead(b, cap, 300) : BtRfRead(b, cap, 300);
    *got = n > 0 ? n : 0;
    return n >= 0;
}

static void LinkClose(HANDLE h)
{
    if (s_tcp) {
        ObdTcpClose();
        return;
    }
    if (s_rf) {
        BtRfClose();
        s_rf = false;
        return;
    }
    PortRelease(h);
    CloseHandle(h);
}

// No SDP (many ELM327 clones answer none, the stack then gives up): its own calls, channel 1 straight
static bool DirectChannel()
{
    static BtRfApi api;   // (the open channel keeps using it)
    if (!BtRfLoad(&api)) {
        Say(L"прямой канал: в btapi.dll нет вызовов RFCOMM");
        return false;
    }
    Say(L"прямой канал RFCOMM 1 (без поиска SDP)");
    s_rf = BtRfOpen(&api, s_devAddr, 1, Say, 10000, 8000);
    return s_rf;
}

// One ELM327 command: its answer up to the prompt '>', the line breaks as spaces (or '\n' with lines). false: the
// port failed.
static bool Elm(HANDLE h, const char* cmd, int waitMs, char* out, int cap, bool lines = false)
{
    char line[32];
    int n = _snprintf(line, sizeof(line) - 1, "%s\r", cmd);
    out[0] = 0;
    if (!LinkWrite(h, line, n))
        return false;
    int len = 0;
    DWORD t0 = GetTickCount();
    bool prompt = false;
    while (!prompt && !s_stop && GetTickCount() - t0 < (DWORD)waitMs) {
        char b[64];
        DWORD got = 0;
        if (!LinkRead(h, b, sizeof(b), &got))
            return false;
        for (DWORD i = 0; i < got; i++) {
            char c = b[i];
            if (c == '>') {
                prompt = true;
                break;
            }
            if (c == '\r' || c == '\n')
                c = lines ? '\n' : ' ';
            bool blank = c == ' ' || c == '\n';
            if (c && len < cap - 1 && !(blank && (len == 0 || out[len - 1] == ' ' || out[len - 1] == '\n')))
                out[len++] = c;
        }
    }
    while (len > 0 && (out[len - 1] == ' ' || out[len - 1] == '\n'))
        len--;
    out[len] = 0;
    if (ObdQuiet(&s_quiet, out)) {   // (the poll's and the add-on's questions alike: lost, connected anew)
        Say(L"адаптер молчит: %d ответов подряд пустые - переподключаю", s_quiet);
        return false;
    }
    return true;
}

// "41 0C 0B B8" -> the data bytes after "410C" (spaces ignored); the count found
// Each command's answer into the log only when it is new
static void Answer(const char* cmd, const char* r, char* last, int cap)
{
    if (!strcmp(last, r))
        return;
    strncpy(last, r, cap - 1);
    last[cap - 1] = 0;
    Say(L"%S → %S", cmd, r[0] ? r : "(нет ответа)");
}

int ObdParseDtc(const char* r, char (*out)[6], int maxN)
{
    int n = 0;
    bool any = false;   // a "43" frame seen
    unsigned char fr[64];
    int frN = 0;
    bool frCan = false;   // a long CAN answer's frame ("0:"): its count after 43 whatever its length
    for (const char* line = r; ; ) {   // each line: its bytes; a "43" starts a frame, "1:".."F:" go on with it
        const char* end = strchr(line, '\n');
        int len = end ? (int)(end - line) : (int)strlen(line);
        char s[160];
        if (len > 159)
            len = 159;
        memcpy(s, line, len);
        s[len] = 0;
        const char* p = s;
        while (*p == ' ')
            p++;
        int part = -1;   // "0:".."F:": a long CAN answer's part
        if (isxdigit((unsigned char)p[0]) && p[1] == ':') {
            part = isdigit((unsigned char)p[0]) ? p[0] - '0' : toupper(p[0]) - 'A' + 10;
            p += 2;
        }
        unsigned char b[64];
        int bn = 0;
        bool hex = true;
        while (*p && hex) {
            while (*p == ' ')
                p++;
            if (!*p)
                break;
            int x;
            if (isxdigit((unsigned char)p[0]) && isxdigit((unsigned char)p[1]) && (!p[2] || p[2] == ' ')
                && sscanf(p, "%2x", &x) == 1 && bn < 64) {
                b[bn++] = (unsigned char)x;
                p += 2;
            } else {
                hex = false;   // "SEARCHING...", "NO DATA", the length line "00A"
            }
        }
        bool starts = hex && bn && b[0] == 0x43 && part <= 0;
        if ((starts || (!end && !len)) && frN) {   // the frame before it ends (or the text): its codes
            int k = 1, count = -1;
            if (frCan || (frN - 1) % 2) {   // CAN: the count after 43
                count = fr[1];
                k = 2;
            }
            for (; k + 1 < frN && n < maxN && count != 0; k += 2) {
                int a = fr[k], c = fr[k + 1];
                if (!a && !c)
                    continue;
                char code[6];
                _snprintf(code, 6, "%c%d%X%X%X", "PCBU"[a >> 6], (a >> 4) & 3, a & 15, c >> 4, c & 15);
                code[5] = 0;
                bool dup = false;
                for (int i = 0; i < n; i++)
                    dup = dup || !strcmp(out[i], code);
                if (!dup)
                    strcpy(out[n++], code);
                if (count > 0)
                    count--;
            }
            frN = 0;
        }
        if (starts) {
            any = true;
            memcpy(fr, b, bn);
            frN = bn;
            frCan = part == 0;
        } else if (hex && part > 0 && frN) {
            for (int i = 0; i < bn && frN < 64; i++)
                fr[frN++] = b[i];
        }
        if (!end) {
            if (frN) {   // the last line was a frame's: once more through the end above
                line = "";
                continue;
            }
            break;
        }
        line = end + 1;
    }
    if (any)
        return n;
    return strstr(r, "NO DATA") ? 0 : -1;   // no codes stored: some cars answer so
}

// The trouble codes asked for (s_dtcWant): read (03) or clear (04, then read). Under the poll's thread.
static void DtcDo(HANDLE h)
{
    int want = s_dtcWant;
    s_dtcWant = 0;
    char r[400];
    if (want == 2) {
        bool ok = Elm(h, "04", 8000, r, sizeof(r)) && strstr(r, "44");
        Say(L"04 (сброс ошибок) → %S", r[0] ? r : "(нет ответа)");
        if (!ok) {
            EnterCriticalSection(&s_cs);
            s_info.dtcState = OBD_DTC_FAILED;
            LeaveCriticalSection(&s_cs);
            return;
        }
    }
    char codes[kObdDtcMax][6];
    int n = Elm(h, "03", 8000, r, sizeof(r), true) ? ObdParseDtc(r, codes, kObdDtcMax) : -1;
    for (char* c = r; *c; c++)
        if (*c == '\n')
            *c = '|';
    Say(L"03 (ошибки) → %.80S", r[0] ? r : "(нет ответа)");
    EnterCriticalSection(&s_cs);
    s_info.dtcState = n < 0 ? OBD_DTC_FAILED : OBD_DTC_READ;
    s_info.dtcN = n < 0 ? 0 : n;
    memcpy(s_info.dtc, codes, sizeof(codes));
    LeaveCriticalSection(&s_cs);
}

// ---- Listening to one CAN ID (obdmon.h): ATH1, ATCAF0, ATCRA <id>, ATMA; any character ends ATMA, then the
// filter off and the poll's settings back
static void MonPublish(const ObdMon* m, int id)
{
    EnterCriticalSection(&s_cs);
    s_info.monId = id;
    s_info.monFrames = m->frames;
    s_info.monFulls = m->fulls;
    strcpy(s_info.monLast, m->last);
    LeaveCriticalSection(&s_cs);
    Changed();
}

static void MonFlush(HANDLE f, ObdMon* m)
{
    DWORD w = 0;
    if (f != INVALID_HANDLE_VALUE && m->recN)
        WriteFile(f, m->rec, m->recN, &w, NULL);
    m->recN = 0;
}

static bool ElmSteps(HANDLE h, const char* const* cmds, int n)   // each answer to the log; false: the link failed
{
    char r[64];
    for (int i = 0; i < n; i++) {
        if (!Elm(h, cmds[i], 2000, r, sizeof(r)))
            return false;
        Say(L"%S → %S", cmds[i][0] ? cmds[i] : "(стоп ATMA)", r[0] ? r : "(нет ответа)");
    }
    return true;
}

// The frames read while ATMA runs: into the file at kObdMonFlush or every second, to the screen 4 times a second; a
// prompt (ATMA ended: BUFFER FULL, STOPPED) - ATMA again, not sooner than 200 ms after the last time
static bool MonRead(HANDLE h, HANDLE f, ObdMon* m, int id)
{
    DWORD shown = 0, flushed = GetTickCount(), again = 0;
    bool ok = true;
    while (ok && s_monWant == id && !s_stop) {
        char b[64];
        DWORD got = 0;
        ok = LinkRead(h, b, sizeof(b), &got);
        int r = ok ? ObdMonFeed(m, b, got, GetTickCount() - s_monT0) : 0;
        if (r & OMF_SAY)
            Say(L"%S", m->say);
        if (r & OMF_RESTART) {
            if (GetTickCount() - again < 200)
                Sleep(200);
            again = GetTickCount();
            ok = LinkWrite(h, "ATMA\r", 5);
        }
        if (m->recN >= kObdMonFlush || GetTickCount() - flushed >= 1000) {
            MonFlush(f, m);
            flushed = GetTickCount();
        }
        if ((r & OMF_NEW) && GetTickCount() - shown >= 250) {
            MonPublish(m, id);
            shown = GetTickCount();
        }
    }
    return ok;
}

static bool Monitor(HANDLE h, int id)   // false: the link lost
{
    static ObdMon m;
    ObdMonInit(&m, id);
    HANDLE f = CreateFile(s_monPath, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    Say(L"слушаю ID %03X: запись %s", id, f != INVALID_HANDLE_VALUE ? L"идёт" : L"не создаётся");
    MonPublish(&m, id);
    char cra[16];
    ObdMonCmd(cra, sizeof(cra), id);
    const char* const start[3] = { "ATH1", "ATCAF0", cra };
    bool ok = ElmSteps(h, start, 3) && LinkWrite(h, "ATMA\r", 5) && MonRead(h, f, &m, id);
    // (HU 2026-11-30: a "v1.5" clone answers a bare "ATCRA" with "?", the filter stays and every PID after is
    // "NO DATA"; ATAR - automatic receive, ELM327 1.0 on - drops it too)
    static const char* const end[4] = { "", "ATAR", "ATCAF1", "ATH0" };
    ok = ok && ElmSteps(h, end, 4);
    MonFlush(f, &m);
    if (f != INVALID_HANDLE_VALUE)
        CloseHandle(f);
    Say(L"слушание %03X: кадров %lu, переполнений %lu, без места %lu", id, m.frames, m.fulls, m.lost);
    MonPublish(&m, -1);
    return ok;
}

// ---- The adapter lent to another program (vobdgw.h, VestaTrip)
// Its settings: told alive between them (they take 3 s and more over Bluetooth)
static bool GwSteps(HANDLE h, const char* const* cmds, int n)
{
    bool ok = true;
    for (int i = 0; ok && i < n; i++) {
        ok = ElmSteps(h, cmds + i, 1);
        VObdGwBeat();
    }
    return ok;
}

static bool GwAside(int id)   // a unit with no engine beside it (VestaTrip's Aisin gearbox, 6A9): not the car's 7xx
{
    return id < 0x700;
}

static bool GwAsideWaits()   // ... a question to one waits: asked with the engine silent too
{
    unsigned char q[16];
    int ans;
    return VObdGwWanted() && VObdGwTake(q, &ans) != 0 && GwAside(q[4] << 8 | q[5]);
}

// The other program's question n to the unit it names, the answer's lines back as frames; the adapter pointed at a unit
// again only when it changes (*setFor: req << 12 | ans)
static bool GwAsk(HANDLE h, LONG n, const unsigned char* q, int ans, int* setFor)
{
    static unsigned char f[kVObdGwFrames][16];
    static char r[1200];   // (40 lines of a long answer)
    int id;
    char hex[16];
    if (!VObdGwHex(q, &id, hex)) {
        VObdGwPut(n, f, 0);
        return true;
    }
    if ((id << 12 | ans) != *setFor) {
        char cmd[kVObdGwCmdMax][16];
        const char* p[kVObdGwCmdMax];
        int k = VObdGwSetup(id, ans, cmd);
        for (int i = 0; i < k; i++)
            p[i] = cmd[i];
        // (the Aisin gearbox's bus: no engine there - the protocol search finds nothing by itself; ATTP: not kept)
        static const char* const can[1] = { "ATTP6" };
        if (GwAside(id) && !GwSteps(h, can, 1))
            return false;
        if (!GwSteps(h, p, k))
            return false;
        *setFor = id << 12 | ans;
    }
    if (!Elm(h, hex, 3000, r, sizeof(r), true))
        return false;
    VObdGwPut(n, f, VObdGwAnswer(r, f, kVObdGwFrames));
    EnterCriticalSection(&s_cs);   // (one of the poll's questions: its value VestaHome's too - the car widget fresh)
    bool took = ObdTake(&s_info, hex, r);
    LeaveCriticalSection(&s_cs);
    if (took)
        Changed();
    return true;
}

enum { kGwVoltMs = 5000 };   // the adapter's voltage asked that often while the add-on holds it

static bool GwVolt(HANDLE h)   // ATRV between the add-on's questions; false: the link lost
{
    char r[32];
    if (!Elm(h, "ATRV", 3000, r, sizeof(r)))
        return false;
    EnterCriticalSection(&s_cs);
    ObdTake(&s_info, "ATRV", r);
    LeaveCriticalSection(&s_cs);
    Changed();
    return true;
}

// While the other program asks: the headers on, its questions; then the poll's settings back. false: the link lost
static bool GwServe(HANDLE h)
{
    static const char* const on[1] = { "ATH1" };
    static const char* const off[4] = { "ATH0", "ATAR", "ATSH7DF", "ATFCSM0" };
    Say(L"адаптер отдан дополнению (вопросы через VestaHome)");
    bool ok = GwSteps(h, on, 1);
    int setFor = -1;
    DWORD voltAt = GetTickCount();
    while (ok && !s_stop && s_monWant < 0 && VObdGwWanted()) {
        VObdGwBeat();
        unsigned char q[16];
        int ans;
        LONG n = VObdGwTake(q, &ans);
        if (n)
            ok = GwAsk(h, n, q, ans, &setFor);
        else
            Sleep(10);
        if (ok && GetTickCount() - voltAt >= kGwVoltMs) {   // (the add-on asks no voltage: VestaHome's own)
            voltAt = GetTickCount();
            ok = GwVolt(h);
        }
    }
    ok = ok && GwSteps(h, off, 4);
    Say(L"адаптер снова у VestaHome");
    return ok;
}

void ObdMonStart(int id, const wchar_t* path, DWORD t0)
{
    wcsncpy(s_monPath, path, MAX_PATH - 1);
    s_monPath[MAX_PATH - 1] = 0;
    s_monT0 = t0;
    InterlockedExchange((LONG*)&s_monWant, id);
}

void ObdMonStop()
{
    InterlockedExchange((LONG*)&s_monWant, -1);
}

// How far the stack got (Ghidra 2026-10-26, BTCELegacy.dll): it posts thread messages to the thread id in
// HKLM\Software\Microsoft\Bluetooth\hci "ThreadinId" - 200 when the RFCOMM channel opens (and writes "SPPBtAddress"
// there), 201 on any close. A failure in under ~4.9 s comes after the link is up (the adapter's SPP service not found by
// the stack's 3-UUID search, or RFCOMM refused); 5 s - the adapter did not answer at all (no power, the phone holds it).
static const wchar_t* kHciKey = L"Software\\Microsoft\\Bluetooth\\hci";

static bool HciThreadSet(DWORD id, DWORD* was, bool* had)   // ours in, the previous one kept (restore: had / was)
{
    HKEY k;
    DWORD disp;
    if (RegCreateKeyEx(HKEY_LOCAL_MACHINE, kHciKey, 0, NULL, 0, kRegAll, NULL, &k, &disp) != ERROR_SUCCESS)
        return false;
    if (had) {
        DWORD sz = sizeof(*was), type;
        *had = RegQueryValueEx(k, L"ThreadinId", NULL, &type, (BYTE*)was, &sz) == ERROR_SUCCESS;
    }
    LONG r = RegSetValueEx(k, L"ThreadinId", 0, REG_DWORD, (const BYTE*)&id, sizeof(id));
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

static void HciThreadRestore(DWORD was, bool had)
{
    HKEY k;
    if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, kHciKey, 0, 0, &k) != ERROR_SUCCESS)
        return;
    if (had)
        RegSetValueEx(k, L"ThreadinId", 0, REG_DWORD, (const BYTE*)&was, sizeof(was));
    else
        RegDeleteValue(k, L"ThreadinId");
    RegCloseKey(k);
}

static void HciEvents(DWORD t0, DWORD wait)   // the stack's 200 / 201 that came, with their times
{
    DWORD until = GetTickCount() + wait;
    for (;;) {
        MSG m;
        while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == 200)
                Say(L"  стек: канал RFCOMM открыт (+%lu мс)", GetTickCount() - t0);
            else if (m.message == 201)
                Say(L"  стек: связь закрыта (+%lu мс)", GetTickCount() - t0);
        }
        if ((LONG)(GetTickCount() - until) >= 0)
            break;
        Sleep(50);
    }
}

static volatile bool s_refused;   // (obd.h ObdRefused)

bool ObdRefused()
{
    return s_refused;
}

// Bluetooth's link: the stack's serial port (*h), else the direct channel (s_rf). false: none.
static bool BtLink(HANDLE* ph)
{
    s_refused = false;
    if (s_sppAddr)
        Say(L"адрес через SDK оболочки (Spp_SetAddr): %d", s_sppAddr(s_devAddr));
    HKEY k;
    DWORD disp;
    LONG rr = RegCreateKeyEx(HKEY_LOCAL_MACHINE, L"Drivers\\BT\\XCBTSER1", 0, NULL, 0, kRegAll, NULL, &k, &disp);
    if (rr == ERROR_SUCCESS) {
        wchar_t w[18];
        MultiByteToWideChar(CP_ACP, 0, s_devAddr, -1, w, 18);
        w[17] = 0;
        rr = RegSetValueEx(k, L"BtAddress", 0, REG_SZ, (BYTE*)w, (wcslen(w) + 1) * sizeof(wchar_t));
        RegCloseKey(k);
    }
    Say(L"адрес %S в XCBTSER1: %s", s_devAddr, rr == ERROR_SUCCESS ? L"записан" : L"ошибка");
    wchar_t port[40];
    HANDLE h = OpenPort(port, 40);
    *ph = h;
    if (h == INVALID_HANDLE_VALUE) {
        Say(L"порт Bluetooth не открылся (Bluetooth оболочки включён?)");
        return false;
    }
    COMMTIMEOUTS to = { MAXDWORD, 0, 300, 0, 2000 };
    BOOL tok = SetCommTimeouts(h, &to);
    Say(L"порт %s открыт, состояние %ld%s", port, (long)PortState(h), tok ? L"" : L", без таймаутов");
    // The stack: up to 5 s for its device chooser, then the address of XCBTSER1, then the link (an adapter holds
    // one link: a phone still connected to it refuses ours). Three tries, each with its time class and the stack's
    // own events into the log ("error 0" is normal: its COM_IOControl does not set the last error).
    MSG qm;
    PeekMessage(&qm, NULL, 0, 0, PM_NOREMOVE);   // (this thread's queue: the stack posts to it)
    DWORD hciWas = 0;
    bool hciHad = false, hciOurs = HciThreadSet(GetCurrentThreadId(), &hciWas, &hciHad);
    DWORD got = 0;
    BOOL ok = FALSE;
    bool refused = false;   // after the link: the same SDP search again would fail again - the direct channel next
    for (int t = 1; t <= 3 && !ok && !refused && !s_stop; t++) {
        DWORD t0 = GetTickCount();
        ok = DeviceIoControl(h, IOCTL_BT_CONNECT, NULL, 0, NULL, 0, &got, NULL);
        DWORD err = ok ? 0 : GetLastError(), ms = GetTickCount() - t0;
        Say(L"подключение %d: %s за %lu мс (%s), ошибка %lu, состояние %ld", t, ok ? L"есть" : L"нет", ms,
            ok ? L"связь" : ms >= 4990 ? L"адаптер не ответил: питание, зажигание, занят телефоном"
                          : L"отказ после связи: служба SPP адаптера или канал RFCOMM",
            err, (long)PortState(h));
        if (hciOurs)
            HciEvents(t0, ok ? 0 : 1000);
        refused = !ok && ms < 4990;
        if (!ok && t < 3 && !refused) {
            PortRelease(h);   // (the next try from an idle port)
            Sleep(2000);
        }
    }
    if (hciOurs) {
        wchar_t a[40] = L"";
        HKEY k;
        if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, kHciKey, 0, 0, &k) == ERROR_SUCCESS) {
            DWORD sz = sizeof(a), type;
            RegQueryValueEx(k, L"SPPBtAddress", NULL, &type, (BYTE*)a, &sz);
            RegCloseKey(k);
        }
        a[39] = 0;
        Say(L"  стек: SPPBtAddress «%s»; ThreadinId был %s%lu", a, hciHad ? L"" : L"не задан, ", hciWas);
        HciThreadRestore(hciWas, hciHad);
    }
    if (!ok && !s_stop) {
        PortRelease(h);
        CloseHandle(h);
        *ph = INVALID_HANDLE_VALUE;
        bool direct = DirectChannel();
        s_refused = refused && !direct;
        return direct;
    }
    return true;
}

// The Wi-Fi adapter's socket (s_tcp): up to 5 s, the address given (the unit in the adapter's network)
static bool TcpLink(unsigned long ip, int port)
{
    s_tcp = ObdTcpOpen(ip, port, 5000);
    Say(L"Wi-Fi: адаптер %S %s", s_devAddr, s_tcp ? L"ответил" : L"не отвечает (ГУ в его сети Wi-Fi? адрес и порт?)");
    return s_tcp;
}

static void ObdSession(HANDLE h);

// The ECU asleep (obdtake.h kObdSleepProbeMs): the adapter's voltage and one question, waited out; false: the link lost
static bool SleepProbe(HANDLE h, bool* asleep)
{
    char r[160];
    if (!Elm(h, "ATRV", 3000, r, sizeof(r)) || !Elm(h, kObdPoll[0], kObdSleepWaitMs, r, sizeof(r)))
        return false;
    EnterCriticalSection(&s_cs);
    ObdTake(&s_info, kObdPoll[0], r);
    LeaveCriticalSection(&s_cs);
    *asleep = !ObdSpoke(kObdPoll[0], r);
    if (!*asleep)
        Say(L"ЭБУ отвечает - опрос и вопросы дополнений снова");
    return true;
}

static DWORD WINAPI ObdThread(LPVOID)
{
    SetState(OBD_CONNECTING);
    HANDLE h = INVALID_HANDLE_VALUE;
    unsigned long ip;
    int port;
    if (!(ObdTcpAddr(s_devAddr, &ip, &port) ? TcpLink(ip, port) : BtLink(&h))) {
        SetState(OBD_FAILED);
        return 0;
    }
    if (s_stop) {
        LinkClose(h);
        s_tcp = false;
        SetState(OBD_IDLE);
        return 0;
    }
    ObdSession(h);
    s_tcp = false;
    return 0;
}

// Connected: the ELM327's start, then the poll until stopped or the link lost (the link closed)
// The adapter's start: reset, protocol search; 0100 again with the headers: each block answering into the log with its CAN id (the user 2026-11-03: which
// blocks the car has - the body's, the climate's may need their own start); then without, for the polls
// True: an ELM327 it is - ATI says so (some clones say only a name) or the car's answer to 0100 came
static bool ElmStart(HANDLE h)
{
    enum { kInits = 9, kSearch = 5 };
    bool elm = false;
    static const char* kInit[kInits] = { "ATZ", "ATE0", "ATL0", "ATI", "ATSP0", "0100", "ATH1", "0100", "ATH0" };
    char r[160];
    s_quiet = 0;
    for (int i = 0; i < kInits && !s_stop; i++) {
        if (!Elm(h, kInit[i], i == kSearch ? 12000 : 4000, r, sizeof(r))) {
            Say(L"%S: порт отказал (%lu)", kInit[i], GetLastError());
            break;
        }
        Say(L"%S → %S", kInit[i], r[0] ? r : "(нет ответа)");
        if (i == 0 && !r[0]) {
            Elm(h, "ATZ", 4000, r, sizeof(r));   // the first command may only wake it
            if (!r[0])
                Elm(h, "ATWS", 4000, r, sizeof(r));
        }
        elm = elm || strstr(r, "ELM") || strstr(r, "41 00") || strstr(r, "4100");
    }
    return elm;
}

// One round of the poll's questions (stopped when an add-on asks); false: the link lost. *asleep: a whole round, no
// value (obdtake.h kObdSleepProbeMs)
static bool PollRound(HANDLE h, char (*last)[64], bool* asleep)
{
    char r[160];
    int i = 0, spoke = 0;
    for (; i < kObdPolls && !s_stop && !VObdGwWanted(); i++) {
        VObdGwBeat();
        if (!Elm(h, kObdPoll[i], 3000, r, sizeof(r))) {
            Say(L"связь потеряна (%lu)", GetLastError());
            return false;
        }
        Answer(kObdPoll[i], r, last[i], 64);
        EnterCriticalSection(&s_cs);
        ObdTake(&s_info, kObdPoll[i], r);
        LeaveCriticalSection(&s_cs);
        spoke += ObdSpoke(kObdPoll[i], r);
    }
    *asleep = i == kObdPolls && !spoke;
    if (*asleep)
        Say(L"ЭБУ не отвечает (зажигание выключено?) - адаптер дополнениям не отдаётся, проверка раз в %d с",
            kObdSleepProbeMs / 1000);
    return true;
}

static void ObdSession(HANDLE h)
{
    if (!ElmStart(h) && !s_stop) {   // (HU: "connected" and empty polls for 20 s before)
        LinkClose(h);
        Say(L"адаптер не отвечает как ELM327 - связь закрыта");
        SetState(OBD_FAILED);
        return;
    }
    SetState(OBD_ON);
    char last[kObdPolls][64];   // (the poll's questions: obdtake.h)
    memset(last, 0, sizeof(last));
    bool alive = true, asleep = false;
    DWORD probeAt = 0;
    while (!s_stop && alive) {
        VObdGwBeat();   // (the add-ons see the adapter up)
        int mon = s_monWant;
        if (mon >= 0) {
            alive = Monitor(h, mon);
            continue;
        }
        if (asleep && !GwAsideWaits()) {   // (the ignition off: not lent, one question now and then)
            if (GetTickCount() - probeAt >= kObdSleepProbeMs) {
                alive = SleepProbe(h, &asleep);
                probeAt = GetTickCount();
                Changed();
            }
            Sleep(500);
            continue;
        }
        if (VObdGwWanted()) {   // (an add-on asks: its questions only, the poll waits)
            alive = GwServe(h);
            continue;
        }
        if (s_dtcWant) {
            DtcDo(h);
            Changed();
        }
        alive = PollRound(h, last, &asleep);
        probeAt = GetTickCount();
        Changed();
        Sleep(500);
    }
    LinkClose(h);
    Say(L"отключено");
    SetState(alive ? OBD_IDLE : OBD_FAILED);
}

void ObdInit(HWND notify, UINT msg, ObdLogFn log)
{
    InitializeCriticalSection(&s_cs);
    s_notify = notify;
    s_msg = msg;
    s_log = log;
    s_info.rpm = s_info.speed = s_info.coolant = s_info.load = s_info.throttle = s_info.fuel = s_info.maf100 = -1;
    s_info.mil = s_info.dtcs = -1;
    s_info.intake = s_info.ambient = -1000;
    s_info.monId = -1;
}

static void DtcAsk(int want)
{
    EnterCriticalSection(&s_cs);
    bool on = s_info.state == OBD_ON;
    s_info.dtcState = !on ? OBD_DTC_FAILED : want == 2 ? OBD_DTC_CLEARING : OBD_DTC_READING;
    LeaveCriticalSection(&s_cs);
    if (on)
        s_dtcWant = want;
    Changed();
}

void ObdReadDtc()
{
    DtcAsk(1);
}

void ObdClearDtc()
{
    DtcAsk(2);
}

void ObdSetSppAddrFn(ObdSppAddrFn fn)
{
    s_sppAddr = fn;
}

void ObdStop()
{
    if (!s_thread)
        return;
    s_stop = true;
    if (WaitForSingleObject(s_thread, 4000) == WAIT_OBJECT_0) {
        CloseHandle(s_thread);
        s_thread = NULL;
    }
}

bool ObdGone()
{
    if (s_thread && WaitForSingleObject(s_thread, 0) == WAIT_OBJECT_0) {
        CloseHandle(s_thread);
        s_thread = NULL;
    }
    return !s_thread;
}

bool ObdStopping()
{
    return s_stop && !ObdGone();
}

void ObdConnect(const char* addr)
{
    ObdStop();
    if (s_thread)   // still stuck in the stack: leave it
        return;
    strncpy(s_devAddr, addr, sizeof(s_devAddr) - 1);
    s_devAddr[sizeof(s_devAddr) - 1] = 0;
    EnterCriticalSection(&s_cs);
    s_info.rpm = s_info.speed = s_info.coolant = s_info.load = s_info.throttle = s_info.fuel = s_info.maf100 = -1;
    s_info.mil = s_info.dtcs = -1;
    s_info.intake = s_info.ambient = -1000;
    s_info.volt[0] = 0;
    LeaveCriticalSection(&s_cs);
    s_stop = false;
    s_monWant = -1;   // (a new link: polled first)
    s_thread = CreateThread(NULL, 0, ObdThread, NULL, 0, NULL);
}

bool ObdOverTcp()
{
    unsigned long ip;
    int port;
    return ObdTcpAddr(s_devAddr, &ip, &port);
}

void ObdGet(ObdInfo* out)
{
    EnterCriticalSection(&s_cs);
    *out = s_info;
    LeaveCriticalSection(&s_cs);
}
