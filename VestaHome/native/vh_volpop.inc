// vh_volpop.inc - part of home.cpp (included there, in order): the volume's small window over the saver and the other
// programs (volpop.h; the user 2026-12-25).
enum { TIMER_VOLPOP = 52 };
static DWORD   s_vpTick;    // the last change
static VolPop  s_vpSeen;

static void VolPopTap(int, int)   // closes it
{
    s_vpTick = GetTickCount() - kVolPopMs;
    PostMessage(s_wnd, WM_TIMER, TIMER_VOLPOP, 0);
}

static PopWin s_volWin = { L"VestaHome_Volume", 150, 150, 500, 180, kVolRx, VolumePanel, VolPopTap, NULL, NULL };   // ScrVolume's

static void VolPopShow()
{
    s_vpTick = GetTickCount();
    if (PopShow(&s_volWin)) {
        SetTimer(s_wnd, TIMER_VOLPOP, 250, NULL);
        VLog(L"громкость: окно поверх (%s)", VhSeen() ? L"заставка или картинка во весь экран" : L"впереди другая программа");
    }
}

static void VolPopTick()
{
    if (GetTickCount() - s_vpTick < (DWORD)kVolPopMs)
        return;
    KillTimer(s_wnd, TIMER_VOLPOP);
    PopHide(&s_volWin);
}

// The MCU's news of the volume: the window when nobody sees it otherwise. Not over the rear camera (its picture is
// what matters), not in the dark (the saver "black": the light is off), not at the start (the level set by us).
static void VolPopNews(int vol, int mute, int src)
{
    bool full = s_screen == S_VIDEO_PLAY && s_vidFull;
    bool bar = VhSeen() && s_barDrawn && !full;
    bool dark = s_screen == S_SAVER && SaverBlack() && VhSeen();
    bool quiet = bar || dark || RvcShown() || GetTickCount() - s_bootTick < 15000;
    if (VolPopStep(&s_vpSeen, vol, mute, src, quiet, GetTickCount()))
        VolPopShow();
}
