// vh_canrec.inc - part of home.cpp (included there, in order; branch canrec): the CAN panel's COM3 recorded raw
// (canrec.h). Diagnostics -> "COM3 панели": the panel ended, COM3 read kCanRecMs into VestaLogs\com3_*.bin, the
// panel started again from \ResidentFlash\CAN; then can.log (its NMEA on COM4) for kCanRecLogMs to compare.
// COM3's thread itself (the recording, the bridge alone, the values decoded, our GPS's lines): com3.cpp; here when
// it runs, the file's name, the marks, the boot job, the screen.

#define WM_APP_CANREC (WM_APP + 40)   // wParam COM3_REC_*; lParam the bytes
enum { TIMER_CANREC = 40, TIMER_CANRECUI = 41, kCanRecLogMs = 120000 };   // (kCanRecMs: canrec.h)

static bool s_canBootOff;             // "CAN-панель при запуске" off at this start: the loader left the panel off
static bool          s_canRecBack;    // the panel started after: it ran, or this boot left it off (the canrec job)
static wchar_t       s_canRecPath[MAX_PATH];
static wchar_t       s_canRecLast[64];   // the last run's result, for the button's line
static wchar_t       s_canRecFailFull[160];   // the failure's full wording: the check window stays open with it
                                              // (the user 2026-11-29); empty - no failure shown
static bool             s_canGpsOn;     // our GPS takes the bridge's lines (it runs): GpsSetSource
static wchar_t          s_canMarkPath[MAX_PATH];   // the marks pressed while it records: <recording>_marks.txt
static wchar_t          s_canMarkLast[48];   // the last mark, for the screen
static int              s_canRecMarkN;
static int              s_canRecStep;          // the step on the screen (canrec.h CanRecSteps)

static DWORD CanPanelPid()   // the panel's process, 0: not running
{
    static TaskInfo s_crTask;
    static wchar_t s_names[TASK_PROC_MAX][40];
    TaskSample(&s_crTask, s_wnd);
    int n = s_crTask.procOk ? s_crTask.procCount : 0;
    for (int i = 0; i < n; i++)
        wcscpy(s_names[i], s_crTask.proc[i].name);
    int at = CanRecPanelAt(s_names, n);
    return at >= 0 ? s_crTask.proc[at].pid : 0;
}

// Our GPS from COM3 while a thread of ours reads it - the bridge or the recording (the panel is off then, COM4 silent:
// vhcan11 28.11, 7 min of the recording with no GPS), else the port
static void CanGpsFollow()
{
    bool want = Com3Reads();
    if (want == s_canGpsOn)
        return;
    s_canGpsOn = want;
    if (want)   // (the lines left from the thread before: not taken as new)
        Com3GpsClear();
    GpsSetSource(want ? Com3GpsLines : NULL);
    VLog(want ? L"CAN без панели: GPS VestaHome - из COM3" : L"CAN без панели: GPS VestaHome - снова с порта");
}

// Each second (the main tick), every 10 s in fact: the bridge started when the panel is off, stopped when it is back
// (COM3 is its then - it may have missed it already: a reboot gives it back for sure)
static void CanBridgeTick(DWORD now)
{
    static DWORD s_last, s_up;
    static int s_exe = -1;
    if (!s_up)
        s_up = now;
    CanGpsFollow();
    if (now - s_last < 10000 || Com3Recording())
        return;
    s_last = now;
    if (s_exe < 0)
        s_exe = GetFileAttributes(kCanPanelExe) != 0xFFFFFFFF;
    if (!s_exe)
        return;
    bool runs = CanPanelPid() != 0;
    if (runs && Com3Reads()) {
        VLog(L"CAN без панели: панель запущена - COM3 отдаю ей");
        Com3Stop();
    }
    if (!VCan3OwnWanted(true, runs, now - s_up, Com3Reads(), s_canBootOff))   // (off: at once, 2026-12-10)
        return;
    Com3Init(s_wnd, WM_APP_CANREC, s_dir);
    Com3Bridge();
    CanGpsFollow();   // (4123: VSP4/VSP5 not there - no port gives them)
}

// boot: this boot is the canrec job's (the panel off, nothing to end, started after)
static void CanRecBegin(bool boot)
{
    wchar_t dir[MAX_PATH], name[40];
    s_canRecFailFull[0] = 0;
    if (!LogDir(dir, s_dir)) {   // records go only to the SD card / USB disk
        wcscpy(s_canRecLast, L"нет SD-карты или USB-диска");
        return;
    }
    Com3Stop();   // the bridge, if it reads COM3 (the recording writes its lines too)
    DWORD pid = CanPanelPid();
    s_canRecBack = pid || boot;
    SYSTEMTIME t;
    GetLocalTime(&t);
    CanRecName(name, 40, &t);
    _snwprintf(s_canRecPath, MAX_PATH, L"%s%s", dir, name);
    s_canRecPath[MAX_PATH - 1] = 0;
    CanRecMarkPath(s_canMarkPath, MAX_PATH, s_canRecPath);
    s_canMarkLast[0] = 0;
    s_canRecMarkN = 0;
    s_canRecStep = 0;
    Com3Init(s_wnd, WM_APP_CANREC, s_dir);
    VLog(L"COM3 панели: запись в %s, панель %s", s_canRecPath, pid ? L"останавливается"
         : boot ? L"не запущена (задание загрузчика)" : L"не запущена");
    DWORD e;
    if (!Com3Record(s_canRecPath, pid, s_canRecBack, &e)) {
        CanRecResult(s_canRecLast, 64, false, 0, CRF_THREAD, e);
        CanRecFailText(s_canRecFailFull, 160, CRF_THREAD, e);
        VLog(L"COM3 панели: %s - %s", s_canRecLast, s_canRecFailFull);
    }
    SetTimer(s_wnd, TIMER_CANRECUI, 1000, NULL);   // the button's seconds (COM4 is quiet meanwhile: no WM_APP_GPS)
}

static void CanRecToggle()   // the diagnostics' button
{
    if (Com3Recording())
        Com3StopAsk();
    else
        CanRecBegin(false);
}

// The panel did not end (TerminateProcess 170, as the shell's): the installer's boot job "canrec" - the next boot
// leaves the panel off (our SwDnl.exe instead of Init.exe) and marks it; VestaHome records then (CanRecAtStart).
// Only an installer signed by the author is run (VestaCore UpdateCheck, as the update from "О системе").
static void CanRecArm()
{
    // (its folder from Tests, or the card's root - the user 2026-11-27: it lay in the root, "нет установщика")
    static const wchar_t* const dirs[4] = { L"\\SDMemory\\VestaHomeInstall\\", L"\\SDMemory\\",
                                            L"\\USBDevice\\VestaHomeInstall\\", L"\\USBDevice\\" };
    bool unsigned_ = false;
    for (int i = 0; i < 4; i++) {
        wchar_t exe[MAX_PATH], sig[MAX_PATH], args[] = L"boot canrec";
        char ver[32];
        unsigned char sha[32];
        _snwprintf(exe, MAX_PATH, L"%sVestaHomeInstall.exe", dirs[i]);
        _snwprintf(sig, MAX_PATH, L"%sVestaHomeInstall.sig", dirs[i]);
        if (GetFileAttributes(exe) == 0xFFFFFFFF)
            continue;
        int r = UpdateCheck(exe, sig, NULL, 0, ver, 32, sha);
        if (r != UPDATE_OK) {
            VLog(L"COM3 панели: установщик %s не проверен (%d) - задание не ставится", exe, r);
            unsigned_ = true;
            continue;
        }
        PROCESS_INFORMATION pi;
        if (CreateProcess(exe, args, NULL, NULL, FALSE, 0, NULL, NULL, NULL, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            wcscpy(s_canRecLast, L"панель не завершилась - перезагрузите ГУ");
            VLog(L"COM3 панели: панель не завершилась - задание загрузчика (%s boot canrec), запись после перезагрузки", exe);
            return;
        }
    }
    wcscpy(s_canRecLast, unsigned_ ? L"VestaHomeInstall.exe: подпись (.sig) не прошла"   // (64 at most: s_canRecLast)
                                   : L"нет VestaHomeInstall.exe на SD или USB");
    VLog(L"COM3 панели: панель не завершилась, установщика с подписью на SD/USB нет - задание не поставлено");
}

// At the start: this boot left the panel off for us (the installer's canrec job wrote canrec.now this boot) - the
// recording, then the panel. The mark is this boot's only: an old one would race Init.exe's panel.
static void CanRecAtStart()
{
    static const wchar_t kMark[] = L"\\SDMemory\\SPIPower_boot\\canrec.now";
    if (GetFileAttributes(kMark) == 0xFFFFFFFF)
        return;
    DeleteFile(kMark);
    CanRecBegin(true);
}

// VestaHome closing while it records: the thread told to stop and waited for - the panel must come back
static void CanRecQuit()
{
    Com3Stop();   // (the bridge too: COM3 let go)
    for (int i = 0; i < 10 && Com3Reads(); i++)
        Sleep(100);
}

// The recording done: can.log (the panel's NMEA on COM4) for kCanRecLogMs, unless it is recorded already
static void CanRecDone(int how, DWORD bytes)   // how: COM3_REC_*
{
    if (how == COM3_REC_PANEL_ON) {
        CanRecArm();
        return;
    }
    bool ok = how == COM3_REC_DONE;
    DWORD err;
    int fail = Com3RecFail(&err);
    CanRecResult(s_canRecLast, 64, ok, bytes, fail, err);
    if (!ok)
        CanRecFailText(s_canRecFailFull, 160, fail, err);
    VLog(ok ? L"COM3 панели: %s" : L"COM3 панели: %s - %s", s_canRecLast, s_canRecFailFull);
    if (ok && s_canRecBack && s_canLog == INVALID_HANDLE_VALUE) {
        CanLogToggle();
        SetTimer(s_wnd, TIMER_CANREC, kCanRecLogMs, NULL);
    }
}

static void CanRecLogEnd()   // TIMER_CANREC
{
    KillTimer(s_wnd, TIMER_CANREC);
    if (s_canLog != INVALID_HANDLE_VALUE)
        CanLogToggle();
}

static void CanRecLabel(wchar_t* s, int n, bool* busy)   // the diagnostics' button
{
    *busy = Com3Recording();
    if (*busy) {
        DWORD left = (kCanRecMs - (GetTickCount() - Com3RecStart())) / 1000;
        _snwprintf(s, n, L"COM3: %u КБ · %u:%02u · стоп", (unsigned)(Com3RecBytes() / 1024), (unsigned)(left / 60),
                   (unsigned)(left % 60));
    } else if (s_canLog != INVALID_HANDLE_VALUE && s_canRecLast[0]) {
        _snwprintf(s, n, L"COM3 есть · пишется can.log");
    } else {
        _snwprintf(s, n, s_canRecLast[0] ? L"COM3 панели: %s" : L"COM3 панели: записать (до 30 мин)", s_canRecLast);
    }
    s[n - 1] = 0;
}

// A step's button while recording: "Готово" / "Пропустить" append its mark (opened, flushed and closed each time - a
// reset keeps it) and go on, "Назад" goes back
static void CanRecMark(int button)
{
    if (!Com3Recording() || s_canRecStep >= CRS_COUNT && button != CRB_BACK)
        return;
    if (CanRecStepMarks(button)) {
        DWORD ms = GetTickCount() - Com3RecStart();
        char line[48];
        CanRecMarkLine(line, 48, ms, s_canRecStep, button == CRB_SKIP);
        HANDLE f = CreateFile(s_canMarkPath, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        DWORD put = 0;
        bool ok = f != INVALID_HANDLE_VALUE && SetFilePointer(f, 0, NULL, FILE_END) != 0xFFFFFFFF &&
                  WriteFile(f, line, (DWORD)strlen(line), &put, NULL) && FlushFileBuffers(f);
        if (f != INVALID_HANDLE_VALUE)
            CloseHandle(f);
        s_canRecMarkN += ok ? 1 : 0;
        _snwprintf(s_canMarkLast, 48, ok ? L"шаг %d %s на %u:%02u" : L"шаг %d: метка не записана", s_canRecStep + 1,
                   button == CRB_SKIP ? L"пропущен" : L"отмечен", (unsigned)(ms / 60000), (unsigned)(ms / 1000 % 60));
        s_canMarkLast[47] = 0;
    }
    s_canRecStep = CanRecStepAfter(s_canRecStep, button);
}

// The check picture's colours (canrec.h CanPart): open / on - its colour, closed / off - grey, not come yet - dim
static COLORREF CanPartColor(int part, COLORREF on)
{
    return part == CNP_ON ? on : part == CNP_OFF ? kMuted : kOff;
}

// A door: closed - a strip along the body's side, open - swung out (side -1 the left, +1 the right)
static void CanDoor(HDC dc, int x, int y, int h, int side, int part)
{
    if (part != CNP_ON) {
        Fill(dc, side < 0 ? x - 6 : x, y, side < 0 ? x : x + 6, y + h, CanPartColor(part, kStop));
        return;
    }
    POINT p[4] = { { x, y }, { x + side * 40, y + 18 }, { x + side * 40, y + 18 + h - 8 }, { x, y + h } };
    Poly(dc, p, 4, kStop);
}

// A turn's arrow at a corner, pointing out (side -1 / +1)
static void CanTurn(HDC dc, int x, int y, int side, int part)
{
    POINT p[3] = { { x + side * 14, y }, { x, y - 9 }, { x, y + 9 } };
    Poly(dc, p, 3, CanPartColor(part, kOrange));
}

// The car from above, its front up, cx its middle, y its top (the beams above it): 100 x 240, the doors 40 out
static void CanCarPic(HDC dc, int cx, int y, const VCan3* c)
{
    int l = cx - 50, r = cx + 50, top = y + 34;
    bool b = c->hasBody, li = c->hasLight;
    int light = c->light;
    if (li && light & (VCL_LOW | VCL_HIGH)) {   // the beams: the low short, the high long
        int len = light & VCL_HIGH ? 34 : 18;
        COLORREF beam = light & VCL_HIGH ? RGB(0xa8, 0xd0, 0xff) : RGB(0xff, 0xd6, 0x5a);
        for (int s = -1; s <= 1; s += 2) {
            int x = cx + s * 32;
            POINT q[4] = { { x - 10, top - 2 }, { x + 10, top - 2 }, { x + 16, top - len }, { x - 16, top - len } };
            Poly(dc, q, 4, beam);
        }
    }
    R(dc, l, top, 100, 240, 26, kPanel, kLine);
    R(dc, l + 8, top + 6, 84, 52, 14, CanPartColor(CanPart(b, (c->open & VCO_HOOD) != 0), kStop));   // the hood
    T(dc, cx, top + 38, L"капот", 13, kInk, 700, AL_MID);
    R(dc, l + 12, top + 66, 76, 28, 8, kLine);    // the windscreen
    R(dc, l + 8, top + 192, 84, 42, 14, CanPartColor(CanPart(b, (c->open & VCO_TRUNK) != 0), kStop));   // the trunk
    T(dc, cx, top + 219, L"багажник", 13, kInk, 700, AL_MID);
    int fl = CanPart(b, (c->open & VCO_FL) != 0), fr = CanPart(b, (c->open & VCO_FR) != 0);
    int rear = CanPart(b, (c->open & VCO_REAR) != 0);   // (one flag for both rear doors)
    CanDoor(dc, l, top + 74, 56, -1, fl);
    CanDoor(dc, r, top + 74, 56, 1, fr);
    CanDoor(dc, l, top + 134, 52, -1, rear);
    CanDoor(dc, r, top + 134, 52, 1, rear);
    int lo = CanPart(li, (light & VCL_LOW) != 0), hi = CanPart(li, (light & VCL_HIGH) != 0);
    int side = CanPart(li, (light & VCL_SIDE) != 0);
    COLORREF head = hi == CNP_ON ? RGB(0xa8, 0xd0, 0xff) : lo == CNP_ON ? RGB(0xff, 0xd6, 0x5a)
                    : side == CNP_ON ? RGB(0xc0, 0x8a, 0x30) : CanPartColor(lo, 0);
    R(dc, l + 6, top - 4, 30, 8, 4, head);    // the headlights
    R(dc, r - 36, top - 4, 30, 8, 4, head);
    COLORREF tail = side == CNP_ON ? RGB(0x90, 0x20, 0x18) : CanPartColor(side, 0);
    R(dc, l + 6, top + 236, 24, 7, 3, tail);   // the side lights at the back
    R(dc, r - 30, top + 236, 24, 7, 3, tail);
    int ff = CanPart(li, (light & VCL_FOGF) != 0), fo = CanPart(li, (light & VCL_FOGR) != 0);
    Disc(dc, l - 8, top + 14, 6, CanPartColor(ff, RGB(0xff, 0xf0, 0xb0)));   // the front fogs
    Disc(dc, r + 8, top + 14, 6, CanPartColor(ff, RGB(0xff, 0xf0, 0xb0)));
    R(dc, cx - 12, top + 238, 24, 8, 3, CanPartColor(fo, RGB(0xff, 0x20, 0x20)));   // the rear fog
    int tl = CanPart(li, (light & VCL_LEFT) != 0), tr = CanPart(li, (light & VCL_RIGHT) != 0);
    CanTurn(dc, l - 6, top + 40, -1, tl);
    CanTurn(dc, r + 6, top + 40, 1, tr);
    CanTurn(dc, l - 6, top + 210, -1, tl);
    CanTurn(dc, r + 6, top + 210, 1, tr);
}

// The wheel turned by the angle CAN gives (as can_panel's @ANG: plus - clockwise on the picture; which way is the
// car's right is what the step "руль" checks)
static void CanWheelPic(HDC dc, int cx, int cy, const VCan3* c)
{
    Disc(dc, cx, cy, 36, CLR_INVALID, c->hasWheel ? kText : kOff);
    double an = c->hasWheel && c->wheel ? (c->wheel - 32767) / 15.0 * 3.14159265 / 180 : 0;
    double s = sin(an), k = cos(an);
    int ux = PxAspX((int)(34 * s), s_asp), uy = (int)(-34 * k), kx = PxAspX((int)(34 * k), s_asp);   // (the Disc's round)
    Line(dc, cx - kx, cy - (int)(34 * s), cx + kx, cy + (int)(34 * s), 4,
         c->hasWheel ? kMuted : kOff);   // the spokes across
    Disc(dc, cx + ux, cy + uy, 6, c->hasWheel ? kOrange : kOff);   // its top mark
    wchar_t w[24];
    CanWheelText(w, 24, c);
    T(dc, cx, cy + 58, w, 15, kText, 700, AL_MID);
}

// A pill: the handbrake, the ignition
static void CanPill(HDC dc, int x, int y, int w, const wchar_t* label, int part, COLORREF on)
{
    R(dc, x, y, w, 28, 14, part == CNP_ON ? on : kPanel, CanPartColor(part, on));
    T(dc, x + w / 2, y + 20, label, 14, part == CNP_ON ? kInk : CanPartColor(part, on), 700, AL_MID);
}

// The diagnostics while it records (instead of its tests and its "Журналы" row; the stop in the bottom bar): the
// car's picture on the left (what CAN says, to check against the car itself), the step and its buttons on the
// right, the wheel and the numbers under them
static void CanRecFailClose()   // A_CANRECCLOSE: back to the diagnostics' tests
{
    s_canRecFailFull[0] = 0;
}

// The recording failed: the window stays, with the failure in full (the button keeps only its code), "again", "close"
static void CanRecFailScreen(HDC dc)
{
    T(dc, 40, 112, L"Запись COM3 не удалась", 19, kText, 700);
    TWrap(dc, 40, 152, s_canRecFailFull, 17, kOrange, 700, 720, 4, 26);
    wchar_t code[80];
    _snwprintf(code, 80, L"На кнопке в диагностике: %s", s_canRecLast);
    code[79] = 0;
    T(dc, 40, 270, code, 14, kMuted, 400, AL_START, 720);
    Button(dc, 40, 300, 240, 52, L"Повторить", B_SEL, IC_NONE, 16, 0, A_CANREC);
    Button(dc, 296, 300, 240, 52, L"Закрыть", B_N, IC_NONE, 16, 0, A_CANRECCLOSE);
}

static bool CanRecScreen(HDC dc)   // false: not recording, no failure to show
{
    if (!Com3Recording() && s_canRecFailFull[0]) {
        CanRecFailScreen(dc);
        return true;
    }
    if (!Com3Recording())
        return false;
    static const wchar_t* const labels[3] = { L"Готово", L"Пропустить", L"Назад" };
    VCan3 c;
    Com3Live(&c);
    CanCarPic(dc, 150, 72, &c);
    CanPill(dc, 40, 362, 104, L"Ручник", CanPart(c.hasHand, c.hand), kStop);
    CanPill(dc, 156, 362, 104, L"Зажигание", CanPart(c.hasBody, c.ign == 5), kOk);
    T(dc, 312, 96, L"Запись COM3 панели", 19, kText, 700);
    wchar_t step[160];
    CanRecStepTitle(step, 160, s_canRecStep);
    T(dc, 312, 126, step, 16, kOrange, 700, AL_START, 460);
    bool done = s_canRecStep >= CRS_COUNT;
    for (int i = 0; i < 3; i++)
        Button(dc, 312 + i * 156, 142, 148, 52, labels[i], done && i < 2 ? B_DIS : i ? B_N : B_SEL, IC_NONE, 16, 0,
               done && i < 2 ? A_NONE : A_CANRECMARK, i);
    wchar_t m[64];
    _snwprintf(m, 64, s_canRecMarkN ? L"Меток: %d · %s" : L"Меток пока нет", s_canRecMarkN, s_canMarkLast);
    m[63] = 0;
    T(dc, 312, 220, m, 14, kMuted, 400, AL_START, 460);
    CanWheelPic(dc, 356, 290, &c);
    wchar_t rows[CRR_COUNT][96];
    CanRecRows(rows, &c);
    for (int i = 0; i < CRR_COUNT; i++)
        T(dc, 420, 254 + i * 24, rows[i], 15, i == CRR_COUNT - 1 ? kMuted : kText, 400, AL_START, 356);
    wchar_t cr[64];   // its stop in the bottom bar, right of "back" (the user 2026-11-28)
    bool busy;
    CanRecLabel(cr, 64, &busy);
    Button(dc, 456, 418, 320, 52, cr, B_SEL, IC_NONE, 16, 0, A_CANREC);
    return true;
}
