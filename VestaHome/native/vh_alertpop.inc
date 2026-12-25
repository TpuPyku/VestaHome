// vh_alertpop.inc - part of home.cpp (included there, in order): the warnings' and the troubles' window with the breaking
// glass over everything (alertpop.h; the user 2026-12-25): an add-on's (its "alert", docs/plugin-api.md 7) and our own
// OBD adapter's new trouble codes. A tap opens what it is about, the cross only closes it.
enum { TIMER_ALERT = 53, kApX = 80, kApY = 64, kApW = 640, kApH = 148, kApCross = 76 };
static AlertPop s_al;

static void AlertPanel(HDC dc)
{
    const AlertMsg& a = s_al.m[0];
    COLORREF c = a.error ? kStop : RGB(255, 176, 32);
    R(dc, kApX, kApY, kApW, kApH, 16, kPanel, c);
    Disc(dc, kApX + 50, kApY + 50, 30, c);
    Ico(dc, IC_WARN, kApX + 30, kApY + 28, 40, RGB(20, 20, 20));
    T(dc, kApX + 96, kApY + 44, a.title, 24, kText, 700, AL_START, kApW - 96 - kApCross);
    TWrap(dc, kApX + 96, kApY + 74, a.text, 17, kText, 400, kApW - 96 - kApCross, 3, 22);
    Ico(dc, IC_CLOSE, kApX + kApW - 54, kApY + 26, 32, kMuted);
    if (s_al.n > 1) {
        wchar_t s[16];
        _snwprintf(s, 16, L"ещё %d", s_al.n - 1);
        T(dc, kApX + kApW - 38, kApY + kApH - 18, s, 14, kMuted, 700, AL_MID);
    }
}

static void AlertOpen(const AlertMsg& a)   // what it is about: the add-on's screen (it is told which), our codes
{
    if (a.plug < 0 || !s_plug[a.plug].hwnd) {
        ShowWindow(s_wnd, SW_SHOW);
        SetForegroundWindow(s_wnd);
        Go(S_OBD_DTC, true);
        Redraw();
        return;
    }
    Plugin& p = s_plug[a.plug];
    int s = PlugOwnFirst(p);
    if (s < 0 && !p.ns)
        return;
    ShowWindow(s_wnd, SW_SHOW);
    SetForegroundWindow(s_wnd);
    PlugOpen(p, s < 0 ? 0 : s);
    PlugSend(p, L"alert.tap\tid=%s", a.id);
}

static void AlertTick();

static void AlertTap(int x, int y)
{
    if (!s_al.n)
        return;   // (closed already, its window not yet)
    AlertMsg a = s_al.m[0];
    AlertClose(&s_al);
    PostMessage(s_wnd, WM_TIMER, TIMER_ALERT, 0);   // (its window: closed by the timer, not within its own message)
    bool cross = x >= kApW - kApCross && y < 84;
    VLog(L"предупреждение: %s", cross ? L"закрыто" : L"открыто касанием");
    if (!cross)
        AlertOpen(a);
}

static PopWin s_alWin = { L"VestaHome_Alert", kApX, kApY, kApW, kApH, 16, AlertPanel, AlertTap, NULL, NULL };

static void AlertTick()   // while there are any
{
    static DWORD s_drawn;   // the shown one's start: another one - drawn anew
    bool dark = s_screen == S_SAVER && SaverBlack() && VhSeen();
    if (!AlertStep(&s_al, RvcShown() || dark, GetTickCount())) {
        PopHide(&s_alWin);
        if (!s_al.n)
            KillTimer(s_wnd, TIMER_ALERT);
        return;
    }
    if (!s_alWin.wnd || s_drawn != s_al.at)
        PopShow(&s_alWin);
    s_drawn = s_al.at;
}

static void AlertAdd(const AlertMsg& a)
{
    int r = AlertPush(&s_al, &a, GetTickCount());
    VLog(L"предупреждение%s: %s - %s", r == AP_DROPPED ? L" (не показано: уже сказано)" : L"", a.title, a.text);
    if (r == AP_DROPPED)
        return;
    if (r == AP_ADDED && AlertGlass(&s_al, GetTickCount()))
        GlassPlay();
    SetTimer(s_wnd, TIMER_ALERT, 250, NULL);
    if (r == AP_CHANGED && s_alWin.wnd)
        PopShow(&s_alWin);
    AlertTick();
}

// Our own OBD adapter's (home.cpp WM_APP_OBD): its count of codes grew, or the lamp was lit
static void AlertObd(int codes, bool lamp)
{
    AlertMsg a;
    memset(&a, 0, sizeof(a));
    a.plug = -1;
    a.error = true;
    wcscpy(a.kind, L"dtc");
    wcscpy(a.title, L"Ошибки двигателя");
    _snwprintf(a.text, 200, L"Кодов в памяти: %d%s. Нажмите, чтобы прочитать.", codes, lamp ? L", горит «Check Engine»" : L"");
    AlertAdd(a);
}
