// vh_popwin.inc - part of home.cpp (included there, in order): a small window over the saver and the other programs - the
// volume's (vh_volpop.inc), the warnings' (vh_alertpop.inc). Its own window, never taking the front: the program under
// it goes on. Drawn in VestaHome's frame at (x, y), as all it draws, and taken from it.
#ifndef WS_EX_NOACTIVATE
#define WS_EX_NOACTIVATE 0x08000000L   // (the PC's header has it from _WIN32_WINNT 0x0500 on)
#endif
struct PopWin {
    const wchar_t* cls;
    int  x, y, w, h, rx;
    void (*draw)(HDC dc);          // the panel, in the frame's place
    void (*tap)(int x, int y);     // a tap (the up: the program under it does not get the rest of the touch)
    HWND    wnd;
    HBITMAP bmp;                   // its picture, only while shown
};

static void PopHide(PopWin* p)
{
    if (p->wnd)
        DestroyWindow(p->wnd);
    p->wnd = NULL;
    if (p->bmp)
        DeleteObject(p->bmp);
    p->bmp = NULL;
}

static LRESULT CALLBACK PopProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    PopWin* p = (PopWin*)GetWindowLong(hwnd, GWL_USERDATA);
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        if (p && p->bmp) {
            HDC dc = CreateCompatibleDC(hdc);
            HGDIOBJ ob = SelectObject(dc, p->bmp);
            BitBlt(hdc, 0, 0, p->w, p->h, dc, 0, 0, SRCCOPY);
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
    case WM_LBUTTONUP:
        if (p)
            p->tap((short)LOWORD(lp), (short)HIWORD(lp));
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

static void PopDraw(PopWin* p)   // its panel into its picture; the frame's own piece put back after
{
    HDC hdc = GetDC(NULL), frame = CreateCompatibleDC(hdc), dc = CreateCompatibleDC(hdc), keep = CreateCompatibleDC(hdc);
    Pix* bits;
    HBITMAP kept = MakeDib(p->w, p->h, &bits);
    if (!p->bmp)
        p->bmp = MakeDib(p->w, p->h, &bits);
    if (kept && p->bmp) {
        HGDIOBJ of = SelectObject(frame, s_back), ok = SelectObject(keep, kept), od = SelectObject(dc, p->bmp);
        BitBlt(keep, 0, 0, p->w, p->h, frame, p->x, p->y, SRCCOPY);
        p->draw(frame);
        BitBlt(dc, 0, 0, p->w, p->h, frame, p->x, p->y, SRCCOPY);
        BitBlt(frame, p->x, p->y, p->w, p->h, keep, 0, 0, SRCCOPY);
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

static HRGN PopShape(const PopWin* p)   // the panel's rounding (CE has no CreateRoundRectRgn): a strip a row in the corners
{
    HRGN all = CreateRectRgn(0, p->rx, p->w, p->h - p->rx);
    for (int i = 0; i < p->rx; i++) {
        int x = 0;
        while (x < p->rx && !CardInside(x, i, p->w, p->h, p->rx))
            x++;
        for (int low = 0; low < 2; low++) {
            int y = low ? p->h - 1 - i : i;
            HRGN row = CreateRectRgn(x, y, p->w - x, y + 1);
            CombineRgn(all, all, row, RGN_OR);
            DeleteObject(row);
        }
    }
    return all;
}

static bool PopShow(PopWin* p)   // drawn (anew) and over everything; true - it was not there before
{
    PopDraw(p);
    bool made = !p->wnd;
    if (made) {
        WNDCLASS wc;
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = PopProc;
        wc.hInstance = GetModuleHandle(NULL);
        wc.lpszClassName = p->cls;
        RegisterClass(&wc);   // (again: refused, the class is there)
        POINT at = { p->x, p->y };
#ifndef UNDER_CE
        ClientToScreen(s_wnd, &at);
#endif
        p->wnd = CreateWindowEx(WS_EX_TOPMOST | WS_EX_NOACTIVATE, p->cls, L"", WS_POPUP, at.x, at.y, p->w, p->h, NULL,
                                NULL, GetModuleHandle(NULL), NULL);
        if (!p->wnd)
            return false;
        SetWindowLong(p->wnd, GWL_USERDATA, (LONG)p);
        SetWindowRgn(p->wnd, PopShape(p), FALSE);   // (the system's from now on)
    }
    SetWindowPos(p->wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(p->wnd, NULL, FALSE);
    return made;
}
