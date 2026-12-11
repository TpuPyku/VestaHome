// com3.cpp - the CAN panel's COM3 read by VestaHome (com3.h).
#include "com3.h"
#include <stdio.h>
#include <string.h>
#include "canrec.h"
#include "vhlog.h"

const wchar_t kCanPanelExe[] = L"\\ResidentFlash\\CAN\\can_panel.exe";

static HWND             s_wnd;
static UINT             s_msg;
static wchar_t          s_dir[MAX_PATH];
static bool             s_made;
static volatile LONG    s_recOn;     // the thread records
static volatile LONG    s_thread;    // the COM3 thread runs: the recording, or the bridge alone
static volatile LONG    s_stop;      // told to stop
static volatile LONG    s_bytes;     // recorded so far
static DWORD            s_start;
static DWORD            s_pid;       // the panel's process, 0: it did not run
static bool             s_back;      // the panel started after
static wchar_t          s_path[MAX_PATH];
static int              s_fail;      // the failure's letter (CRF_*) and its GetLastError: the thread writes them
static DWORD            s_err;       // before the message, the window reads them after
// the decoded values while it reads: the thread writes, the screen reads a copy; the bridge's GPS lines
static CRITICAL_SECTION s_cs;
static VCan3            s_live;
static CanGpsQ          s_gpsQ;

void Com3Init(HWND wnd, UINT msg, const wchar_t* exeDir)
{
    if (s_made)
        return;
    InitializeCriticalSection(&s_cs);
    s_made = true;
    s_wnd = wnd;
    s_msg = msg;
    wcsncpy(s_dir, exeDir, MAX_PATH - 1);
}

bool Com3Reads()
{
    return s_thread != 0;
}

bool Com3Recording()
{
    return s_recOn != 0;
}

DWORD Com3RecStart()
{
    return s_start;
}

DWORD Com3RecBytes()
{
    return (DWORD)s_bytes;
}

int Com3RecFail(DWORD* err)
{
    *err = s_err;
    return s_fail;
}

void Com3Live(VCan3* c)
{
    EnterCriticalSection(&s_cs);
    *c = s_live;
    LeaveCriticalSection(&s_cs);
}

int Com3GpsLines(char* buf, int cap)   // (vgps's thread)
{
    EnterCriticalSection(&s_cs);
    int n = CanGpsTake(&s_gpsQ, buf, cap);
    LeaveCriticalSection(&s_cs);
    return n;
}

void Com3GpsClear()
{
    EnterCriticalSection(&s_cs);
    s_gpsQ.n = 0;
    LeaveCriticalSection(&s_cs);
}

static void PanelBack()
{
    if (!s_back)
        return;
    PROCESS_INFORMATION pi;
    if (CreateProcess(kCanPanelExe, NULL, NULL, NULL, FALSE, 0, NULL, NULL, NULL, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        VLog(L"COM3 панели: панель запущена снова");
    } else {
        VLog(L"COM3 панели: панель не запустилась, ошибка %lu - перезагрузите ГУ", GetLastError());
    }
}

// The panel ended and gone (its handle signalled within 3 s). The shell and VestaHome itself answer
// TerminateProcess 170 while their threads sit in drivers' calls (PROJECT.md) - the panel may too: then false,
// it keeps COM3 and runs on, so it is not started a second time.
static bool EndPanel()
{
    HANDLE h = OpenProcess(0, FALSE, s_pid);
    if (!h) {
        VLog(L"COM3 панели: процесс панели не открыть, ошибка %lu", GetLastError());
        return false;
    }
    BOOL ok = TerminateProcess(h, 1);
    DWORD err = ok ? 0 : GetLastError();
    bool gone = WaitForSingleObject(h, 3000) == WAIT_OBJECT_0;
    CloseHandle(h);
    VLog(L"COM3 панели: TerminateProcess %s (ошибка %lu), процесс %s", ok ? L"да" : L"нет", err,
         gone ? L"завершился" : L"остался");
    return gone;
}

// The bridge's ports (canrec.h; VestaCore VCan3OwnWanted): the panel's own - COM4 (RMC, @ANG, "@,"), COM5 / COM7 (the
// navigators: RMC, GGA). COM4/COM5 the way the panel writes them: vsp.dll's memory (canrec.h CanVspPut; the
// "VSP4:" device the bridge opened before 2026-12-09 is not there - Vl10 and every log: no port opened); COM7 a port.
// One that does not open is left out.
struct CanPort { HANDLE h, mutex, map; unsigned char* view; };

static const wchar_t* const kCanOuts[3] = { L"COM4 ", L"COM5 ", L"COM7:" };

static void PortShut(CanPort* p)
{
    if (p->view)
        UnmapViewOfFile(p->view);
    if (p->map)
        CloseHandle(p->map);
    if (p->mutex)
        CloseHandle(p->mutex);
    if (p->h != INVALID_HANDLE_VALUE)
        CloseHandle(p->h);
    memset(p, 0, sizeof(*p));
    p->h = INVALID_HANDLE_VALUE;
}

// vsp.dll's mutex and memory of index n, only if it made them (the panel's firmware): ours alone would be no port
static bool VspOpen(int n, CanPort* p)
{
    wchar_t name[24];
    _snwprintf(name, 24, L"vsp_mutex_%d", n);
    p->mutex = CreateMutex(NULL, FALSE, name);
    if (p->mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        _snwprintf(name, 24, L"vsp_map_file_%d", n);
        p->map = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 0x1000, name);
        if (p->map && GetLastError() == ERROR_ALREADY_EXISTS)
            p->view = (unsigned char*)MapViewOfFile(p->map, FILE_MAP_WRITE, 0, 0, 0);
    }
    if (!p->view)
        PortShut(p);
    return p->view != NULL;
}

static bool PortOpen(int i, CanPort* p)   // the bridge's port i
{
    if (i < 2)
        return VspOpen(4 + i, p);
#ifdef UNDER_CE
    p->h = CreateFile(kCanOuts[i], GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    return p->h != INVALID_HANDLE_VALUE;
#else
    return false;
#endif
}

static void BridgeOpen(CanPort* p)   // (p: closed ones)
{
    wchar_t got[48] = L"";
    for (int i = 0; i < 3; i++)
        if (PortOpen(i, &p[i]))
            wcscat(got, kCanOuts[i]);
    VLog(L"CAN без панели: GPS и руль из COM3 в %s", got[0] ? got : L"(ни один порт не открылся)");
}

static void Put(CanPort* p, const char* s)
{
    DWORD put;
    if (p->view) {   // (abandoned - a reader ended holding it: the mutex is ours all the same)
        if (WaitForSingleObject(p->mutex, 500) == WAIT_TIMEOUT)
            return;
        CanVspPut(p->view, s);
        ReleaseMutex(p->mutex);
    } else if (p->h != INVALID_HANDLE_VALUE) {
        WriteFile(p->h, s, (DWORD)strlen(s), &put, NULL);
    }
}

static void GpsLine(const char* s)   // (the thread)
{
    EnterCriticalSection(&s_cs);
    CanGpsPut(&s_gpsQ, s);
    LeaveCriticalSection(&s_cs);
}

static void PutLine(CanPort* h, int ports, const char* s)   // to the ports of the mask (1 COM4, 2 COM5, 4 COM7), our GPS
{
    for (int i = 0; i < 3; i++)
        if (ports & 1 << i)
            Put(&h[i], s);
    GpsLine(s);
}

// The panel's lines made from the values (VestaCore vcan3) and the ports each goes to (1 COM4, 2 COM5, 4 COM7)
struct BridgeLine { int due; bool (*make)(const VCan3*, char*, int); int ports; };
static const BridgeLine kLines[4] = { { CBO_POS, VCan3Rmc, 7 }, { CBO_POS, VCan3Gga, 6 }, { CBO_POS, VCan3Car, 1 },
                                      { CBO_ANG, VCan3Ang, 1 } };

static void BridgeWrite(CanPort* h, const VCan3* c, CanOut* o)
{
    char s[128];
    int due = CanBridgeDue(c, o, GetTickCount());
    for (int k = 0; k < 4; k++)
        if ((due & kLines[k].due) && kLines[k].make(c, s, 128))
            PutLine(h, kLines[k].ports, s);
}

// One thread's COM3: the port (VestaCore vcan3shm: VestaTrip, if it reads it, lets it go at once), or on the PC a
// recording from the unit played back at its pace (com3_replay.bin beside the exe; it wins over a COM3 the PC may have)
struct Com3In {
    HANDLE owner, com;
    bool   replay;
};

static void InOpen(Com3In* in)
{
    VCan3Want(true);
    in->owner = VCan3OwnerWait(3000);
    in->com = VCan3PortOpen(10);   // (the ended panel's handle goes a little later)
    in->replay = false;
#ifndef UNDER_CE
    wchar_t rp[MAX_PATH];
    _snwprintf(rp, MAX_PATH, L"%scom3_replay.bin", s_dir);
    rp[MAX_PATH - 1] = 0;
    HANDLE rf = CreateFile(rp, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    in->replay = rf != INVALID_HANDLE_VALUE;
    if (in->replay) {
        if (in->com != INVALID_HANDLE_VALUE)
            CloseHandle(in->com);
        in->com = rf;
    }
#endif
}

static void InClose(Com3In* in)
{
    if (in->com != INVALID_HANDLE_VALUE)
        CloseHandle(in->com);
    VCan3OwnerDrop(in->owner);
    VCan3Want(false);
}

// One chunk of the replay [ms u32][len u16][bytes], given when its time comes; false - its end
static bool ReplayRead(HANDLE com, unsigned char* buf, int cap, DWORD* got)
{
    unsigned char h[6];
    DWORD r = 0;
    if (!ReadFile(com, h, 6, &r, NULL) || r != 6)
        return false;
    DWORD at = h[0] | h[1] << 8 | h[2] << 16 | (DWORD)h[3] << 24, len = h[4] | h[5] << 8;
    while (GetTickCount() - s_start < at && !s_stop)
        Sleep(10);
    ReadFile(com, buf, len < (DWORD)cap ? len : (DWORD)cap, got, NULL);
    return true;
}

static bool InRead(const Com3In* in, unsigned char* buf, int cap, DWORD* got)   // false - the replay's end
{
    *got = 0;
    if (in->replay)
        return ReplayRead(in->com, buf, cap, got);
    if (!ReadFile(in->com, buf, cap, got, NULL))
        Sleep(50);
    return true;
}

// The recording's file (rec), or none; false - the thread cannot go on (s_fail, s_err)
static bool OutOpen(const Com3In* in, bool rec, HANDLE* f)
{
    *f = in->com == INVALID_HANDLE_VALUE || !rec ? INVALID_HANDLE_VALUE
         : CreateFile(s_path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    bool ok = rec ? *f != INVALID_HANDLE_VALUE : in->com != INVALID_HANDLE_VALUE;
    if (!ok) {
        s_err = GetLastError();
        s_fail = in->com == INVALID_HANDLE_VALUE ? CRF_PORT : CRF_FILE;
        VLog(s_fail == CRF_PORT ? L"COM3 панели: COM3 не открылся, ошибка %lu"
                                : L"COM3 панели: файл не создаётся, ошибка %lu", s_err);
    }
    return ok;
}

static void Decoded(VCan3* dec, CanPort* outs, CanOut* sent)   // new values: shared, the screen's copy, the bridge
{
    VCan3ShmPut(dec);
    EnterCriticalSection(&s_cs);
    s_live = *dec;
    LeaveCriticalSection(&s_cs);
    BridgeWrite(outs, dec, sent);
}

static bool Going(bool rec)   // not told to stop, the recording's time not over
{
    return !s_stop && (!rec || GetTickCount() - s_start < kCanRecMs);
}

static void Recorded(HANDLE f, const unsigned char* buf, DWORD got)   // into the recording's file: the chunk, its time
{
    static unsigned char out[6 + 512];
    int n = CanRecPack(out, GetTickCount() - s_start, buf, (int)got);
    DWORD put;
    if (n && WriteFile(f, out, n, &put, NULL))
        InterlockedExchangeAdd((LONG*)&s_bytes, (LONG)got);
}

// The loop: COM3 read (into the file when rec), decoded, bridged - till "stop", the recording's time or the replay's end
static void Loop(const Com3In* in, HANDLE f, bool rec, VCan3* dec)
{
    static unsigned char buf[512];
    CanPort outs[3];
    CanOut sent;
    memset(&sent, 0, sizeof(sent));
    memset(outs, 0, sizeof(outs));
    outs[0].h = outs[1].h = outs[2].h = INVALID_HANDLE_VALUE;
    BridgeOpen(outs);   // (while it records too: the navigators keep their GPS)
    DWORD got;
    while (Going(rec) && InRead(in, buf, sizeof(buf), &got)) {
        if (rec)
            Recorded(f, buf, got);
        if (VCan3Feed(dec, buf, (int)got))   // (one writer: this thread; the screen takes a copy)
            Decoded(dec, outs, &sent);
    }
    for (int i = 0; i < 3; i++)
        PortShut(&outs[i]);
}

static void Ended(bool rec, bool ok, const VCan3* dec)
{
    if (rec) {
        PanelBack();
        PostMessage(s_wnd, s_msg, ok ? COM3_REC_DONE : COM3_REC_FAILED, s_bytes);
        InterlockedExchange((LONG*)&s_recOn, 0);
    } else {
        VLog(L"CAN без панели: остановлен, кадров %lu", dec->frames);
    }
    InterlockedExchange((LONG*)&s_thread, 0);
}

// arg non-NULL: the recording (the panel ended first, the file, the panel back after), NULL: the bridge alone
static DWORD WINAPI Thread(LPVOID arg)
{
    bool rec = arg != NULL;
    if (rec && s_pid && !EndPanel()) {
        PostMessage(s_wnd, s_msg, COM3_REC_PANEL_ON, 0);   // the panel runs on, COM3 is its: the boot job instead
        InterlockedExchange((LONG*)&s_recOn, 0);
        InterlockedExchange((LONG*)&s_thread, 0);
        return 0;
    }
    Com3In in;
    InOpen(&in);
    HANDLE f;
    bool ok = OutOpen(&in, rec, &f);
    static VCan3 dec;
    VCan3Init(&dec);
    if (ok)
        Loop(&in, f, rec, &dec);
    if (f != INVALID_HANDLE_VALUE)
        CloseHandle(f);
    InClose(&in);
    Ended(rec, ok, &dec);
    return 0;
}

static bool Start(LPVOID arg)
{
    HANDLE h = CreateThread(NULL, 0, Thread, arg, 0, NULL);
    if (h)
        CloseHandle(h);
    return h != NULL;
}

bool Com3Bridge()
{
    s_stop = 0;
    s_thread = 1;
    bool ok = Start(NULL);
    if (!ok)
        s_thread = 0;
    return ok;
}

bool Com3Record(const wchar_t* path, DWORD panelPid, bool panelBack, DWORD* err)
{
    wcsncpy(s_path, path, MAX_PATH - 1);
    s_path[MAX_PATH - 1] = 0;
    s_pid = panelPid;
    s_back = panelBack;
    s_stop = 0;
    s_bytes = 0;
    EnterCriticalSection(&s_cs);
    VCan3Init(&s_live);
    LeaveCriticalSection(&s_cs);
    s_start = GetTickCount();
    s_recOn = 1;
    s_thread = 1;
    bool ok = Start((LPVOID)1);
    if (!ok) {
        *err = GetLastError();
        s_recOn = s_thread = 0;
    }
    return ok;
}

void Com3StopAsk()
{
    InterlockedExchange((LONG*)&s_stop, 1);
}

void Com3Stop()
{
    if (!s_thread)
        return;
    InterlockedExchange((LONG*)&s_stop, 1);
    for (int i = 0; i < 30 && s_thread; i++)
        Sleep(100);
}
