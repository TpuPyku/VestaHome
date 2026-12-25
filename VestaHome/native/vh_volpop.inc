// vh_volpop.inc - part of home.cpp (included there, in order): the volume's small window over the saver and the other
// programs (volpop.h; the user 2026-12-25). Its own window, never taking the front: the program under it goes on.
enum { kVpW = 500, kVpH = 180, kVpX = 150, kVpY = 150 };   // ScrVolume's panel
enum { TIMER_VOLPOP = 52 };
#ifndef WS_EX_NOACTIVATE
#define WS_EX_NOACTIVATE 0x08000000L   // (the PC's header has it from _WIN32_WINNT 0x0500 on)
#endif
static const wchar_t kVpClass[] = L"VestaHome_Volume";
static HWND    s_vpWnd;
static HBITMAP s_vpBmp;     // its picture, only while shown
static DWORD   s_vpTick;    // the last change
static VolPop  s_vpSeen;

static void VolPopHide()
{
    if (s_vpWnd)
        DestroyWindow(s_vpWnd);
    s_vpWnd = NULL;
    if (s_vpBmp)
        DeleteObject(s_vpBmp);
    s_vpBmp = NULL;
}

static LRESULT CALLBACK VolPopProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        if (s_vpBmp) {
            HDC dc = CreateCompatibleDC(hdc);
            HGDIOBJ ob = SelectObject(dc, s_vpBmp);
            BitBlt(hdc, 0, 0, kVpW, kVpH, dc, 0, 0, SRCCOPY);
            SelectObject(dc, ob);
            DeleteDC(dc);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
#ifndef UNDER_CE
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
#endif
    case WM_LBUTTONUP:   // a tap closes it (the up: the program under it does not get the rest of the touch)
        s_vpTick = GetTickCount() - kVolPopMs;
        PostMessage(s_wnd, WM_TIMER, TIMER_VOLPOP, 0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

// The panel drawn in VestaHome's frame, as all it draws, and taken from it: the frame's own piece put back after
static void VolPopDraw()
{
    HDC hdc = GetDC(NULL), frame = CreateCompatibleDC(hdc), dc = CreateCompatibleDC(hdc), keep = CreateCompatibleDC(hdc);
    Pix* bits;
    HBITMAP kept = MakeDib(kVpW, kVpH, &bits);
    if (!s_vpBmp)
        s_vpBmp = MakeDib(kVpW, kVpH, &bits);
    if (kept && s_vpBmp) {
        HGDIOBJ of = SelectObject(frame, s_back), ok = SelectObject(keep, kept), od = SelectObject(dc, s_vpBmp);
        BitBlt(keep, 0, 0, kVpW, kVpH, frame, kVpX, kVpY, SRCCOPY);
        VolumePanel(frame);
        BitBlt(dc, 0, 0, kVpW, kVpH, frame, kVpX, kVpY, SRCCOPY);
        BitBlt(frame, kVpX, kVpY, kVpW, kVpH, keep, 0, 0, SRCCOPY);
        SelectObject(frame, of);
        SelectObject(keep, ok);
        SelectObject(dc, od);
    }
#ifndef UNDER_CE
    GdiFlush();
#endif
    if (kept)
        DeleteObject(kept);
    DeleteDC(keep);
    DeleteDC(dc);
    DeleteDC(frame);
    ReleaseDC(NULL, hdc);
}

static HRGN VolPopShape()   // the panel's rounding (CE has no CreateRoundRectRgn): a strip a row in the corners
{
    HRGN all = CreateRectRgn(0, kVolRx, kVpW, kVpH - kVolRx);
    for (int i = 0; i < kVolRx; i++) {
        int x = 0;
        while (x < kVolRx && !CardInside(x, i, kVpW, kVpH, kVolRx))
            x++;
        for (int low = 0; low < 2; low++) {
            int y = low ? kVpH - 1 - i : i;
            HRGN row = CreateRectRgn(x, y, kVpW - x, y + 1);
            CombineRgn(all, all, row, RGN_OR);
            DeleteObject(row);
        }
    }
    return all;
}

static void VolPopShow()
{
    static bool s_registered;
    if (!s_registered) {
        WNDCLASS wc;
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = VolPopProc;
        wc.hInstance = GetModuleHandle(NULL);
        wc.lpszClassName = kVpClass;
        s_registered = RegisterClass(&wc) != 0;
    }
    VolPopDraw();
    s_vpTick = GetTickCount();
    if (!s_vpWnd) {
        POINT at = { kVpX, kVpY };
#ifndef UNDER_CE
        ClientToScreen(s_wnd, &at);
#endif
        s_vpWnd = CreateWindowEx(WS_EX_TOPMOST | WS_EX_NOACTIVATE, kVpClass, L"", WS_POPUP, at.x, at.y, kVpW, kVpH, NULL,
                                 NULL, GetModuleHandle(NULL), NULL);
        if (!s_vpWnd)
            return;
        SetWindowRgn(s_vpWnd, VolPopShape(), FALSE);   // (the system's from now on)
        SetTimer(s_wnd, TIMER_VOLPOP, 250, NULL);
        VLog(L"громкость: окно поверх (%s)", VhSeen() ? L"заставка или картинка во весь экран" : L"впереди другая программа");
    }
    SetWindowPos(s_vpWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(s_vpWnd, NULL, FALSE);
}

static void VolPopTick()
{
    if (GetTickCount() - s_vpTick < (DWORD)kVolPopMs)
        return;
    KillTimer(s_wnd, TIMER_VOLPOP);
    VolPopHide();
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
