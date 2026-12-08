// vh_update.inc - part of home.cpp (included there, in order): VestaHome updated from "О системе" (the user
// 2026-11-25: after a restart VestaHome had to be closed within 30 s or the installer found its files held). The
// installer on the SD card or USB disk (VestaHomeInstall\VestaHomeInstall.exe) tells its version and is signed by
// the author (VestaHomeInstall.sig; VestaCore vupdate.h); a newer one - a boot job on \SDMMC and a restart: the loader
// (VestaStub) runs the installer before VestaHome and its add-ons start, if the exe still has the SHA-256 checked here,
// and leaves its outcome in \SDMMC\VestaUpdate.res, shown here after.
// The set from the card (the PC program's VestaBundle\, 2026-12-04): its installer is taken first while the set is
// still to install (VestaCore UpdateSetPending: bundle.txt against its result.txt) - the same boot job puts VestaHome
// and the set's programs; the set's outcome (\SDMMC\VestaBundle.res) is shown once, the screen opened for it.
#include "updarm.h"
#define WM_APP_UPDATE (WM_APP + 35)

enum { kUpdDirN = 3 };
static const wchar_t* const kUpdDirs[kUpdDirN] = { L"\\SDMemory\\VestaBundle\\", L"\\SDMemory\\VestaHomeInstall\\",
                                                   L"\\USBDevice\\VestaHomeInstall\\" };
static const wchar_t kUpdJob[] = L"\\SDMMC\\VestaUpdate.job";
static const wchar_t kUpdRes[] = L"\\SDMMC\\VestaUpdate.res";
static const wchar_t kSetRes[] = L"\\SDMMC\\VestaBundle.res";
static const wchar_t kSetOnly[] = L"\\SDMMC\\VestaBundle.only";   // the set's version: its programs alone (UPDGO_SET)

struct UpdState {
    int           state;    // 0 not looked, 1 looking, 2 looked
    int           result;   // UPDATE_*, -1 no installer on the cards
    char          ver[32];
    char          set[32];  // the set's version when its installer is the one found ("" - a plain installer)
    unsigned char sha[32];
    wchar_t       exe[MAX_PATH];
};
static UpdState      s_upd;
static UpdState      s_updNew;    // the thread's, taken by the window (WM_APP_UPDATE)
static volatile LONG s_updBusy;
static wchar_t       s_updLast[200];   // the last update's outcome (VestaUpdate.res), "" none
static wchar_t       s_setLast[600];   // the set's outcome (VestaBundle.res), "" none
static bool          s_setShow;        // the screen opened for it once the cards are looked at
static bool          s_updAuto;        // the look started by a card put in (UpdOnCard)
static char          s_updOffered[64]; // what that offered already this run ("" none): not again for the same
static bool          s_updArmed;       // "Обновить" armed the boot install (UpdGo): the card must stay in

// A small file whole, 0-ended (cap with the 0); its length, -1 none.
static int UpdFileRead(const wchar_t* path, char* t, int cap)
{
    DWORD got = 0;
    HANDLE f = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return -1;
    ReadFile(f, t, cap - 1, &got, NULL);
    CloseHandle(f);
    t[got] = 0;
    return (int)got;
}

// The set in dir still to install: its version to set ("" - none, or installed already).
static void UpdSetLook(const wchar_t* dir, char* set)
{
    wchar_t p[MAX_PATH];
    static char bt[4096], rt[4096];   // (bundle.txt's version line is at its top; one thread looks)
    _snwprintf(p, MAX_PATH, L"%sbundle.txt", dir);
    int n = UpdFileRead(p, bt, sizeof(bt));
    _snwprintf(p, MAX_PATH, L"%sresult.txt", dir);
    int m = UpdFileRead(p, rt, sizeof(rt));
    if (n < 0 || !UpdateSetPending(bt, n, m < 0 ? NULL : rt, m, set, 32))
        set[0] = 0;
}

static DWORD WINAPI UpdThread(LPVOID)
{
    UpdState u;
    memset(&u, 0, sizeof(u));
    u.result = -1;
    for (int i = 0; i < kUpdDirN && u.result < 0; i++) {
        wchar_t sig[MAX_PATH];
        if (i == 0) {   // the set's folder: only while its set is still to install
            UpdSetLook(kUpdDirs[0], u.set);
            if (!u.set[0])
                continue;
        } else {
            u.set[0] = 0;
        }
        _snwprintf(u.exe, MAX_PATH, L"%sVestaHomeInstall.exe", kUpdDirs[i]);
        _snwprintf(sig, MAX_PATH, L"%sVestaHomeInstall.sig", kUpdDirs[i]);
        if (GetFileAttributes(u.exe) != 0xFFFFFFFF)
            u.result = UpdateCheck(u.exe, sig, NULL, 0, u.ver, 32, u.sha);
    }
    u.state = 2;
    s_updNew = u;
    PostMessage(s_wnd, WM_APP_UPDATE, 0, 0);
    return 0;
}

static void UpdCheckStart()
{
    if (InterlockedExchange((LONG*)&s_updBusy, 1))
        return;
    s_upd.state = 1;
    HANDLE t = CreateThread(NULL, 0, UpdThread, NULL, 0, NULL);
    if (t)
        CloseHandle(t);
    else
        s_updBusy = 0;
}

static int UpdVsMine()   // the card's version against ours (>0 newer)
{
    char mine[32];
    WideCharToMultiByte(CP_ACP, 0, VhVersion(), -1, mine, 32, NULL, NULL);
    return UpdateVersionCmp(s_upd.ver, mine);
}

static int UpdWhat()   // a signed installer of a newer VestaHome, or of a set still to install: what it puts (UPDGO_*)
{
    if (s_upd.state != 2 || s_upd.result != UPDATE_OK)
        return UPDGO_NONE;
    return UpdGoWhat(UpdVsMine(), s_upd.set[0] != 0, UpdateVersionCmp(s_upd.ver, UPD_SET_ONLY_FROM) >= 0);
}

static bool UpdReady()
{
    return UpdWhat() != UPDGO_NONE;
}

// A card put in (the timer's media check; the user 2026-12-06: "обновление предлагается если флешку вставить?"): the
// cards looked at; something to install there - its screen opened (UpdTaken), once a run for the same.
static void UpdOnCard()
{
    s_updAuto = true;
    UpdCheckStart();
}

static void UpdTaken()   // WM_APP_UPDATE: the look is done
{
    s_upd = s_updNew;
    s_updBusy = 0;
    VLog(L"обновление: на карте %S%s%S, проверка %d", s_upd.ver[0] ? s_upd.ver : "-", s_upd.set[0] ? L", набор " : L"",
         s_upd.set, s_upd.result);
    char what[64];
    _snprintf(what, 63, "%s|%s", s_upd.ver, s_upd.set);
    what[63] = 0;
    bool offer = s_updAuto && UpdReady() && s_screen != S_UPDATE && strcmp(what, s_updOffered);
    s_updAuto = false;
    if (offer) {
        strcpy(s_updOffered, what);
        VLog(L"обновление: вставлена карта с %S - экран обновления открыт", what);
    }
    if (s_setShow || offer) {   // the set just installed: its outcome on the screen, once; or the card's offer
        s_setShow = false;
        Go(S_UPDATE, true);
        Redraw();
    }
}

// The loader on the unit knows the boot job (stubcan.h): its file read whole (it is ~100 KB)
static bool StubCanUpdate()
{
    HANDLE f = CreateFile(L"\\ResidentFlash\\navigation\\app\\G3NavHMI.exe", GENERIC_READ,
                          FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return false;
    DWORD n = GetFileSize(f, NULL), got = 0;
    unsigned char* b = n && n < (4u << 20) ? (unsigned char*)malloc(n) : NULL;
    bool can = b && ReadFile(f, b, n, &got, NULL) && StubKnowsUpdate(b, (int)got);
    free(b);
    CloseHandle(f);
    return can;
}

// An old loader (stubcan.h): the installer opened as by hand - it puts the new loader too
static void UpdByHand()
{
    PROCESS_INFORMATION pi;
    bool run = CreateProcess(s_upd.exe, NULL, NULL, NULL, FALSE, 0, NULL, NULL, NULL, &pi) != 0;
    if (run) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    VLog(L"обновление: загрузчик старый (не знает задания) - установщик %s %s", s_upd.exe, run ? L"открыт" : L"не запустился");
    wcscpy(s_status, run ? L"загрузчик старый: открыт установщик, обновите в нём" : L"установщик не запустился");
}

// At the start: our boot install still armed (the factory flag with our SwDnl.exe on the card: the silent update's
// loader part, or "Обновить" not followed by the restart) - its screen with the red line, the card to stay in.
static void UpdArmedLook()
{
    if (GetFileAttributes(L"\\ResidentFlash\\SwUpdate.flag") == 0xFFFFFFFF ||
        GetFileAttributes(L"\\SDMemory\\SwDnl.exe") == 0xFFFFFFFF)
        return;
    s_updArmed = true;
    VLog(L"обновление: установка при загрузке заряжена - экран обновления, карту не вынимать");
    Go(S_UPDATE, true);
    UpdCheckStart();
}

// The installer asked first (updarm.h): its loaders other than the unit's - it arms the boot install as the first one
// (Main.exe runs it in place of the shell: the loaders change too). What follows (UPDARM_*).
static int UpdArmAsk()
{
    wcscpy(s_status, L"готовлю установку…");
    Redraw();
    UpdateWindow(s_wnd);
    wchar_t cmd[16] = L"vh-arm";
    PROCESS_INFORMATION pi;
    bool started = CreateProcess(s_upd.exe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, NULL, &pi) != 0;
    bool finished = false;
    DWORD code = 2;
    if (started) {
        finished = WaitForSingleObject(pi.hProcess, 90000) == WAIT_OBJECT_0;
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    int what = UpdArmWhat(started, finished, code);
    VLog(L"обновление: установщик vh-arm - %s, код %u -> %d", started ? (finished ? L"ответил" : L"не ответил за 90 с")
                                                             : L"не запустился", (unsigned)code, what);
    return what;
}

// A small file written through to the disk (the MCU's reset is a power cut: the cache would never reach \SDMMC)
static bool UpdFileWrite(const wchar_t* path, const char* t, int n)
{
    HANDLE f = n > 0 ? CreateFile(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_WRITE_THROUGH, NULL)
                     : INVALID_HANDLE_VALUE;
    DWORD w = 0;
    bool ok = f != INVALID_HANDLE_VALUE && WriteFile(f, t, n, &w, NULL) && (int)w == n && FlushFileBuffers(f);
    if (f != INVALID_HANDLE_VALUE)
        CloseHandle(f);
    return ok;
}

// "Обновить": the installer asked (UpdArmAsk) - the boot install armed (the loaders change), or the loader's boot job
// (VestaHome alone, or the set's programs alone: kSetOnly, the set's version in it - the installer's vh-silent leaves
// VestaHome and the loaders as they are); the user turns the unit off and on (kOffOn: no restart of ours), it installs
// before VestaHome starts.
static void UpdGo()
{
    int go = UpdWhat();
    if (go == UPDGO_NONE || s_updArmed)
        return;
    if (!StubCanUpdate()) {
        UpdByHand();
        return;
    }
    int arm = go == UPDGO_SET ? UPDARM_SILENT_ONLY : UpdArmAsk();
    if (arm == UPDARM_ARMED || arm == UPDARM_UNKNOWN) {   // (unknown: it may arm yet - the card stays in all the same)
        s_updArmed = true;
        VLog(L"обновление: до %S с загрузчиком - установка при загрузке, как первая", s_upd.ver);
        _snwprintf(s_status, 96, L"%s - установка пройдёт при загрузке", kOffOn);
        s_status[95] = 0;
        return;
    }
    char t[700];
    int n = UpdateJobText(s_upd.exe, s_upd.ver, s_upd.sha, t, sizeof(t));
    // On the disk at once (the testers 2026-11-28: "Обновить" restarted, nothing installed - the MCU's reset is a power
    // cut: the job left in the file system's cache never reached \SDMMC; the power button's off is one too). The set
    // alone marked first: the job never runs without its mark.
    bool ok = go == UPDGO_SET ? UpdFileWrite(kSetOnly, s_upd.set, (int)strlen(s_upd.set)) : (DeleteFile(kSetOnly), true);
    ok = ok && UpdFileWrite(kUpdJob, t, n);
    if (!ok) {
        DeleteFile(kSetOnly);
        wcscpy(s_status, L"не удалось записать задание обновления");
        return;
    }
    DeleteFile(kUpdRes);
    VLog(L"обновление: задание до %S%s%S (%s), просьба выключить и включить ГУ", s_upd.ver,
         go == UPDGO_SET ? L", только программы набора " : L"", go == UPDGO_SET ? s_upd.set : "", s_upd.exe);
    _snwprintf(s_status, 96, go == UPDGO_SET ? L"%s - установятся программы набора, VestaHome прежний" :
               arm == UPDARM_SILENT ? L"%s - обновление пройдёт при загрузке"
                                    : L"%s - обновится VestaHome, загрузчик прежний", kOffOn);
    s_status[95] = 0;
}

// An outcome the installer left (UTF-16 "ok|fail\n<version>\n<what>"): r holds it, ver and why point into it (NULL
// none); false - no file.
static bool UpdResRead(const wchar_t* path, wchar_t* r, int cap, wchar_t** ver, wchar_t** why)
{
    int n = UpdFileRead(path, (char*)r, (cap - 1) * 2);
    if (n < 0)
        return false;
    r[n / 2] = 0;
    *ver = wcschr(r, L'\n');
    *why = *ver ? wcschr(*ver + 1, L'\n') : NULL;
    if (*ver)
        *(*ver)++ = 0;
    if (*why)
        *(*why)++ = 0;
    return true;
}

// The last update's outcome (the installer run by the loader): logged at the start, shown on the screen.
static void UpdResultLoad()
{
    static wchar_t r[600];
    wchar_t *ver, *why;
    if (!UpdResRead(kUpdRes, r, 600, &ver, &why))
        return;
    if (!wcscmp(r, L"ok"))
        _snwprintf(s_updLast, 200, L"Последнее обновление: установлена %s", ver ? ver : L"?");
    else
        _snwprintf(s_updLast, 200, L"Последнее обновление не удалось: %s", why ? why : L"?");
    s_updLast[199] = 0;
    VLog(L"обновление: %s", s_updLast);
}

// The set's outcome (the boot job or the loader's update): read once - the file deleted, the screen opened for it.
static void SetResultLoad()
{
    static wchar_t r[2100];
    wchar_t *ver, *why;
    if (!UpdResRead(kSetRes, r, 2100, &ver, &why))
        return;
    DeleteFile(kSetRes);
    for (wchar_t* c = why; c && *c; c++)   // (its lines as one text: the screen wraps it)
        if (*c == L'\n')
            *c = L' ';
    _snwprintf(s_setLast, 600, L"%s%s", wcscmp(r, L"ok") ? L"Не всё установлено. " : L"", why ? why : L"?");
    s_setLast[599] = 0;
    VLog(L"набор с карты: %s", s_setLast);
    s_setShow = true;
    UpdCheckStart();
}

static void ScrUpdate(HDC dc)
{
    Frame(dc, L"Обновление VestaHome");
    Panel(dc, 16, 68, 768, 344);
    T(dc, 40, 112, L"Установлена", 17, kMuted, 400);
    T(dc, 760, 112, VhVersion(), 17, kText, 700, AL_END);
    wchar_t s[200], v[40];
    MultiByteToWideChar(CP_ACP, 0, s_upd.ver, -1, v, 40);
    const wchar_t* line;
    COLORREF c = kText;
    if (s_updArmed) {
        line = L"Установка заряжена: пройдёт при следующей загрузке ГУ, вместе с загрузчиком VestaHome";
        c = kOrange;
    } else if (s_upd.state < 2) {
        line = L"Ищу установщик на SD-карте и флешке…";
    } else if (s_upd.result < 0) {
        line = L"Установщика нет: положите папку VestaHomeInstall из архива в корень SD-карты или флешки";
        c = kMuted;
    } else if (s_upd.result == UPDATE_NO_MARK || s_upd.result == UPDATE_NO_FILE) {
        line = L"VestaHomeInstall.exe на карте не читается или старый (без версии) — скачайте архив заново";
        c = kStop;
    } else if (s_upd.result != UPDATE_OK) {
        _snwprintf(s, 200, L"%s %s: %s", L"На карте", v, s_upd.result == UPDATE_NO_SIG ?
                   L"нет подписи VestaHomeInstall.sig — скопируйте папку из архива целиком" :
                   L"подпись не подходит — файл изменён, не запускаю");
        line = s;
        c = kStop;
    } else if (s_upd.set[0]) {   // the set from the card
        wchar_t sv[32];
        MultiByteToWideChar(CP_ACP, 0, s_upd.set, -1, sv, 32);
        int go = UpdWhat();
        _snwprintf(s, 200, L"Набор программ %s (VestaHome %s) — %s", sv, v, go == UPDGO_ALL ? L"можно установить" :
                   go == UPDGO_SET ? L"можно установить его программы, VestaHome останется прежним" :
                   L"VestaHome в нём старее установленного: запишите набор заново программой на ПК");
        line = s;
        c = go != UPDGO_NONE ? kOrange : kStop;
    } else {
        int cmp = UpdVsMine();
        _snwprintf(s, 200, L"На карте %s — %s", v, cmp > 0 ? L"новее, можно обновить" :
                   cmp == 0 ? L"та же версия" : L"старее установленной");
        line = s;
        c = cmp > 0 ? kOrange : kMuted;
    }
    T(dc, 40, 160, L"На карте", 17, kMuted, 400);
    TWrap(dc, 40, 196, line, 16, c, 400, 720, 3, 24);
    if (s_setLast[0])   // (the set's outcome over the last update's: the same run)
        TWrap(dc, 40, 250, s_setLast, 13, kMuted, 400, 720, 4, 17);
    else if (s_updLast[0])
        TWrap(dc, 40, 266, s_updLast, 14, kMuted, 400, 720, 2, 20);
    bool ready = UpdReady() && !s_updArmed;
    if (ready || s_updArmed)   // (the user 2026-12-06: red, the card out before the end - the factory updater's screen)
        T(dc, 40, 288, L"НЕ ВЫНИМАЙТЕ КАРТУ ДО ПОЛНОЙ УСТАНОВКИ", 17, kStop, 700);
    TWrap(dc, 40, 318, s_updArmed ? L"Выключите и включите ГУ кнопкой громкости: установка пройдёт при загрузке."
                                  : L"После «Обновить» выключите и включите ГУ кнопкой громкости: установка пройдёт до запуска VestaHome.",
          13, kDim, 400, 720, 2, 18);
    Button(dc, 40, 338, 260, 56, L"Проверить снова", s_upd.state == 1 || s_updArmed ? B_DIS : B_N, IC_REFRESH, 15, 26,
           A_UPDCHECK);
    Button(dc, 316, 338, 444, 56, L"Обновить", ready ? B_SEL : B_DIS, IC_DOWN, 15, 26, A_UPDGO);
}
