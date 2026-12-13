// vh_homegrid.inc - part of home.cpp (included there, in order): the main screen's widgets on the free grid (the Dusk
// mockup, the user 2026-12-11): their places in the ini (home.grid; an ini of before taken over from the old pages),
// shown / hidden, and arranging them (a hold on the main screen or "Виджеты главной -> Расставить"): carried, resized
// by the corner, hidden by the x; "Добавить" the list of all, "Как было", "Готово". The rules: wggrid.cpp.

static bool BarLeft() { return s_cfg.barLeft; }

// Its place in home.grid as read (s_cfg.homeGrid), if there is one.
static void HomeGridFind(const wchar_t* key, WgBox* b)
{
    WgGridFind(s_cfg.homeGrid, key, b);
}

// The places of the widgets known now (s_cfg.homeBox), each made good (wggrid.cpp WgSettle) in their order: home.grid's;
// without it (an ini of before) the old pages' places - each old cell 2 x 2 of the grid, the screen as it was.
static void HomeGridApply()
{
    int n = WgCount(), mw[kWgMax], mh[kWgMax];
    WgBox box[kWgMax];
    if (!s_cfg.homeGrid[0]) {
        int shapes[kWgMax];
        for (int i = 0; i < n; i++)
            shapes[i] = WgOn(s_cfg.homeOrder[i]) ? WgShapeOf(s_cfg.homeOrder[i]) : WS_HIDDEN;
        WgFromShapes(shapes, n, kWgPages, box);
    }
    for (int i = 0; i < n; i++) {
        int id = s_cfg.homeOrder[i], w, h;
        WgSizes(id, &w, &h, &mw[i], &mh[i]);
        if (s_cfg.homeGrid[0]) {
            WgBox b = { WG_NEED, 0, 0, w, h };
            box[i] = b;
            HomeGridFind(WgKey(id), &box[i]);
        }
        if (!WgOn(id))   // (a locked one keeps its place: its cells stay taken)
            box[i].page = WG_OFF;
    }
    WgSettle(box, n, mw, mh, kWgPages);
    for (int i = 0; i < n; i++)
        s_cfg.homeBox[s_cfg.homeOrder[i]] = box[i];
}

static bool WgKnownKey(const wchar_t* k) { return WgKnown(k, (int)wcslen(k)); }

// home.grid to save: the places of the widgets placed, then those of home.grid's not known now (a card's, an add-on's
// not come yet: their places kept for when they come).
static void HomeGridText()
{
    static wchar_t out[kHomeGrid];
    out[0] = 0;
    for (int i = 0; i < WgCount(); i++) {
        int id = s_cfg.homeOrder[i];
        if (WgOn(id) && s_cfg.homeBox[id].page >= 0)
            WgGridAppend(out, kHomeGrid, WgKey(id), s_cfg.homeBox[id]);
    }
    WgGridKeep(s_cfg.homeGrid, WgKnownKey, out, kHomeGrid);
    wcscpy(s_cfg.homeGrid, out);
}

static int s_edPage;   // the page being arranged
static const wchar_t* s_edMsg;   // the arranging's word (no room) in place of its hint, NULL: the hint

// A widget shown (on the first free place of its size from the page in front, its least if no room for it) or hidden;
// saved.
static void WgShow(int id, bool show)
{
    int page = s_screen == S_WGEDIT ? s_edPage : s_homePage, w, h, mw, mh;
    WgSizes(id, &w, &h, &mw, &mh);
    WgBox& b = s_cfg.homeBox[id];
    b.page = WG_OFF;
    s_edMsg = NULL;
    if (show) {
        s_cfg.homeHide[id] = false;
        if (!WgFirstFree(s_cfg.homeBox, WgCount(), id, w, h, page, kWgPages, &b) &&
            !WgFirstFree(s_cfg.homeBox, WgCount(), id, mw, mh, page, kWgPages, &b))
            wcscpy(s_status, s_edMsg = L"нет места на страницах главной");
    } else {
        s_cfg.homeHide[id] = true;
    }
    SaveCfg();
}

static const wchar_t* WgKindWord(int id);   // (vh_plugins.inc: an add-on's gauge / chart)

// "2 × 2 · стр. 1", hidden: "2 × 2 · скрыт" (the size it comes in); an add-on's gauge or chart says so first (its
// title is the sensor's alone, the user 2026-12-13)
static void WgPlaceText(int id, wchar_t* out, int cap)
{
    int w, h, mw, mh;
    WgSizes(id, &w, &h, &mw, &mh);
    const WgBox& b = s_cfg.homeBox[id];
    bool on = WgShown(id) && b.page >= 0;
    if (on)
        _snwprintf(out, cap, L"%s%d × %d · стр. %d", WgKindWord(id), b.w, b.h, b.page + 1);
    else
        _snwprintf(out, cap, L"%s%d × %d · скрыт", WgKindWord(id), w, h);
    out[cap - 1] = 0;
}

// ---- arranging (S_WGEDIT)
enum { TIMER_WGHOLD = 48, kWgHoldMs = 1000, kWgEdPer = 10, kWgFlipMs = 800 };
static WgBox s_edUndo[kWgMax];   // as it was when arranging began ("Как было")
static bool  s_edUndoHide[kWgMax];
static bool  s_edList;           // "Добавить": the list of all
static int   s_edListPage;
static DWORD s_edFlipTick;       // a widget carried to the screen's edge: the page turned then
static int   s_edCarry = -1;     // the widget the finger carries (its corner: s_edSize), -1 none
static bool  s_edSize;

static int HomeEditPages()   // the pages used and an empty one after them (to carry a widget to)
{
    WgPlace at[kWgMax];
    int pages = HomeLayout(at) + 1;
    return pages > kWgPages ? kWgPages : pages;
}

static void HomeEditOpen()
{
    memcpy(s_edUndo, s_cfg.homeBox, sizeof(s_edUndo));
    memcpy(s_edUndoHide, s_cfg.homeHide, sizeof(s_edUndoHide));
    s_edPage = s_homePage;
    s_edList = false;
    s_edMsg = NULL;
    Go(S_WGEDIT, true);
}

static int ClampI(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void HomeEditDo(int action, int arg)
{
    int ids[kWgMax], pages = (WgListIds(ids) + kWgEdPer - 1) / kWgEdPer;
    switch (action) {
    case A_WGARRANGE:
        HomeEditOpen();
        break;
    case A_WGEPAGE:
        if (s_edList)
            s_edListPage = ClampI(s_edListPage + arg, 0, pages - 1);
        else
            s_edPage = ClampI(s_edPage + arg, 0, HomeEditPages() - 1);
        break;
    case A_WGADDLIST:
        s_edList = !s_edList;
        s_edListPage = 0;
        break;
    case A_WGUNDO:
        memcpy(s_cfg.homeBox, s_edUndo, sizeof(s_edUndo));
        memcpy(s_cfg.homeHide, s_edUndoHide, sizeof(s_edUndoHide));
        SaveCfg();
        break;
    case A_WGDONE:
        if (s_edList) {
            s_edList = false;
            break;
        }
        s_homePage = s_edPage;
        Back();
        break;
    }
}

// The widget carried (A_WGGRAB) or its corner pulled (A_WGSIZE) by the finger now: where it would go (false: nowhere).
static bool HomeEditTarget(bool size, int id, WgBox* to)
{
    RECT g = HomeGridArea();
    int gw = g.right - g.left, gh = g.bottom - g.top, dx = s_vt.x - s_vt.px, dy = s_vt.y - s_vt.py;
    WgPlace p = WgPlaceOf(s_cfg.homeBox[id]);
    WgBox all[kWgMax];
    memcpy(all, s_cfg.homeBox, sizeof(all));
    if (size) {
        int w, h, mw, mh;
        WgSizes(id, &w, &h, &mw, &mh);
        int cw = WgEdgeAt(p.x + p.w + kGridGap + dx, g.left, gw, kGridCols, kGridGap) - all[id].col;
        int ch = WgEdgeAt(p.y + p.h + kGridGap + dy, g.top, gh, kGridRows, kGridGap) - all[id].row;
        if (!WgResize(all, WgCount(), id, cw, ch, mw, mh))
            return false;
    } else {
        int col = ClampI(WgEdgeAt(p.x + dx, g.left, gw, kGridCols, kGridGap), 0, kGridCols - all[id].w);
        int row = ClampI(WgEdgeAt(p.y + dy, g.top, gh, kGridRows, kGridGap), 0, kGridRows - all[id].h);
        if (!WgMoveTo(all, WgCount(), id, s_edPage, col, row))
            return false;
    }
    *to = all[id];
    return true;
}

// The finger moved: a widget pressed (its body, its corner) is taken - carried from here on (the frames that follow
// draw it under the finger, their buttons in another order: s_pressed off); the frame again; at the screen's left /
// right edge the page turns (once a while). false: no widget taken.
static bool HomeEditCarry()
{
    static int s_lx, s_ly;
    if (s_edCarry < 0) {
        if (s_pressed < 0 || (s_btns[s_pressed].action != A_WGGRAB && s_btns[s_pressed].action != A_WGSIZE))
            return false;
        s_edCarry = s_btns[s_pressed].arg;
        s_edSize = s_btns[s_pressed].action == A_WGSIZE;
        s_pressed = -1;
        s_edMsg = NULL;
    }
    if (!s_edSize && (s_vt.x < 14 || s_vt.x > 786) && GetTickCount() - s_edFlipTick > kWgFlipMs) {
        s_edFlipTick = GetTickCount();
        s_edPage = ClampI(s_edPage + (s_vt.x < 14 ? -1 : 1), 0, HomeEditPages() - 1);
    } else if (abs(s_vt.x - s_lx) < 3 && abs(s_vt.y - s_ly) < 3) {
        return true;
    }
    s_lx = s_vt.x;
    s_ly = s_vt.y;
    Redraw();
    return true;
}

// Let go: the widget where it was carried / its new size, if there is room; saved.
static void HomeEditDrop(bool dragged)
{
    WgBox to;
    int id = s_edCarry;
    s_edCarry = -1;
    if (!dragged)
        return;
    if (!HomeEditTarget(s_edSize, id, &to)) {
        s_edMsg = L"там занято — виджет остался на месте";
        return;
    }
    s_cfg.homeBox[id] = to;
    SaveCfg();
}

// A widget in the arranging: drawn without its own buttons, with the accent's outline, the x and the corner.
static void EditMarks(HDC dc, const WgPlace& p, int id)
{
    R(dc, p.x - 2, p.y - 2, p.w + 4, p.h + 4, 20, CLR_INVALID, kOrange);
    bool dx = Zone(p.x + p.w - 28, p.y - 4, 32, 32, A_WGHIDE, id);   // (inside the gaps: not over the neighbours')
    Disc(dc, p.x + p.w - 4, p.y + 4, 13, dx ? kInk : kStop);
    Line(dc, p.x + p.w - 9, p.y - 1, p.x + p.w + 1, p.y + 9, 2, kText);
    Line(dc, p.x + p.w - 9, p.y + 9, p.x + p.w + 1, p.y - 1, 2, kText);
    bool ds = Zone(p.x + p.w - 28, p.y + p.h - 28, 32, 32, A_WGSIZE, id);
    int hx = p.x + p.w - 4, hy = p.y + p.h - 4;
    Disc(dc, hx, hy, 13, ds ? kInk : kOrange);
    Line(dc, hx - 7, hy + 5, hx + 5, hy - 7, 2, ds ? kOrange : kInk);
    Line(dc, hx - 1, hy + 5, hx + 5, hy - 1, 2, ds ? kOrange : kInk);
}

static void WgDrawBare(int id, HDC dc, const WgPlace& p)   // its look only: its buttons not taken
{
    int nb = kBtnCount, zi = s_zoneIdx, pressed = s_pressed;
    s_pressed = -1;
    WgDraw(id, dc, p.x, p.y, p.w, p.h);
    kBtnCount = nb;
    s_zoneIdx = zi;
    s_pressed = pressed;
}

// The page's free cells dashed (the ones under the widget carried too).
static void EditCells(HDC dc)
{
    WgBox cell = { s_edPage, 0, 0, 1, 1 };
    for (cell.row = 0; cell.row < kGridRows; cell.row++)
        for (cell.col = 0; cell.col < kGridCols; cell.col++) {
            WgPlace c = WgPlaceOf(cell);
            if (WgFree(s_cfg.homeBox, WgCount(), s_edCarry, cell))
                DashRect(dc, c.x, c.y, c.w, c.h, 12, kDim);
        }
}

// The widget carried (or resized) under the finger, the cells where it would go lit.
static void EditCarried(HDC dc, const WgPlace* at, int carried)
{
    bool size = s_edSize;
    WgBox to = s_cfg.homeBox[carried];
    bool lit = HomeEditTarget(size, carried, &to);   // where it goes: the cells lit (under the one carried, over
    WgPlace t = WgPlaceOf(to), p = at[carried];      // the one resized)
    if (lit && !size)
        RSoft(t.x, t.y, t.w, t.h, 16);
    if (size) {
        p.w += s_vt.x - s_vt.px;
        p.h += s_vt.y - s_vt.py;
    } else {
        if (p.page == s_edPage)
            DashRect(dc, p.x, p.y, p.w, p.h, 16, kMuted);   // where it was
        p.x += s_vt.x - s_vt.px;
        p.y += s_vt.y - s_vt.py;
    }
    p.w = p.w < 40 ? 40 : p.w;
    p.h = p.h < 40 ? 40 : p.h;
    WgDrawBare(carried, dc, size ? at[carried] : p);
    if (lit)
        R(dc, t.x, t.y, t.w, t.h, 16, CLR_INVALID, kOrange);
    EditMarks(dc, p, carried);
}

static void HomeEditGrid(HDC dc)
{
    EditCells(dc);
    int carried = s_edCarry;
    WgPlace at[kWgMax];
    HomeLayout(at);
    for (int id = 0; id < WgCount(); id++)   // the bodies (carried), then the x and the corners over them
        if (at[id].page == s_edPage && id != carried) {
            WgDrawBare(id, dc, at[id]);
            Zone(at[id].x, at[id].y, at[id].w, at[id].h, A_WGGRAB, id);
        }
    for (int id = 0; id < WgCount(); id++)
        if (at[id].page == s_edPage && id != carried)
            EditMarks(dc, at[id], id);
    if (carried >= 0)
        EditCarried(dc, at, carried);
}

// A widget's row in "Добавить": its icon, name and its source's pill (the user 2026-12-13: where its data comes from,
// not "новый"), size and page; the switch - a locked add-on widget's dimmed under a lock (it does not turn on).
static void EditListRow(HDC dc, int id, int x, int y, int rw)
{
    bool on = WgShown(id), locked = WgLocked(id), d = Zone(x, y, rw, 56, A_WGVIS, id);
    R(dc, x, y, rw, 56, 14, d ? kOrange : kPanel2);
    COLORREF fg = d ? kInk : on ? kText : kDim;
    Ico(dc, WgIcon(id), x + 14, y + 16, 24, d ? kInk : on ? kOrange : kDim);
    const wchar_t* src = WgSrc(id);
    int pw = TextWidth(dc, src, 11, 700) + 16, room = rw - 140 - (locked ? 30 : 0);
    int end = T(dc, x + 50, y + 26, WgName(id), 16, fg, 700, AL_START, room - pw - 8);
    R(dc, end + 8, y + 11, pw, 20, 10, d ? Mix(kInk, kOrange, 60) : Mix(kText, kPanel2, 28));
    T(dc, end + 8 + pw / 2, y + 26, src, 11, d ? kInk : locked ? kDim : kMuted, 700, AL_MID);
    wchar_t s[32];
    WgPlaceText(id, s, 32);
    T(dc, x + 50, y + 46, s, 12, d ? kInk : kMuted, 400, AL_START, rw - 140);
    if (locked)   // (its add-on's key missing: "нужен ключ" on a tap)
        Ico(dc, IC_LOCK, x + rw - 100, y + 16, 24, d ? kInk : kDim);
    R(dc, x + rw - 68, y + 14, 52, 28, 14, on ? kOrange : locked ? Mix(kPanel, kPanel2, 128) : kPanel);   // the switch
    Disc(dc, on ? x + rw - 30 : x + rw - 54, y + 28, 10, on ? kInk : locked ? kDim : kMuted);
}

// "Добавить": every widget (its source on it) with its size and page and a switch; switched on it takes the first
// free place from the page being arranged.
static void HomeEditList(HDC dc)
{
    int ids[kWgMax], n = WgListIds(ids), pages = (n + kWgEdPer - 1) / kWgEdPer;
    s_edListPage = ClampI(s_edListPage, 0, pages - 1);
    int left = BarLeft() ? 100 : 16, pw = 800 - 16 - left, rw = (pw - 48) / 2;   // (right of the bar on the left)
    Panel(dc, left, 16, pw, 388, 20);
    T(dc, left + 24, 58, L"Виджеты", 20, kText, 700);
    T(dc, left + pw - 24, 56, s_edMsg ? s_edMsg : L"включённый встаёт на первое свободное место", 13,
      s_edMsg ? kOrange : kMuted, 400, AL_END, pw - 160);
    for (int i = s_edListPage * kWgEdPer; i < n && i < (s_edListPage + 1) * kWgEdPer; i++) {
        int k = i % kWgEdPer;
        EditListRow(dc, ids[i], left + 16 + k % 2 * (rw + 16), 72 + k / 2 * 64, rw);
    }
}

// The arranging's buttons: in the bar's place - at the bottom, or on the left as the main screen's bar (screen.bar)
static void HomeEditBar(HDC dc, int page, int pages)
{
    wchar_t s[24];
    if (BarLeft()) {
        R(dc, 12, 64, 76, 404, 22, kPanel);
        Button(dc, 20, 68, 60, 48, NULL, page > 0 ? B_N : B_DIS, IC_BACK, 15, 24, A_WGEPAGE, -1);
        _snwprintf(s, 24, L"%d / %d", page + 1, pages);
        T(dc, 50, 140, s, 14, kText, 700, AL_MID, 70);
        Button(dc, 20, 152, 60, 48, NULL, page < pages - 1 ? B_N : B_DIS, IC_NEXT, 15, 24, A_WGEPAGE, 1);
        Button(dc, 20, 214, 60, 48, NULL, s_edList ? B_SEL : B_N, IC_ADD, 15, 24, A_WGADDLIST);
        Button(dc, 20, 276, 60, 48, NULL, B_N, IC_REFRESH, 15, 24, A_WGUNDO);
        Button(dc, 20, 400, 60, 60, L"Готово", B_PRI, IC_NONE, 12, 0, A_WGDONE);
        return;
    }
    R(dc, 12, 412, 776, 60, 22, kPanel);
    Button(dc, 24, 420, 60, 44, NULL, page > 0 ? B_N : B_DIS, IC_BACK, 15, 24, A_WGEPAGE, -1);
    _snwprintf(s, 24, L"Стр. %d из %d", page + 1, pages);
    T(dc, 136, 447, s, 15, kText, 700, AL_MID, 100);
    Button(dc, 188, 420, 60, 44, NULL, page < pages - 1 ? B_N : B_DIS, IC_NEXT, 15, 24, A_WGEPAGE, 1);
    Button(dc, 280, 420, 176, 44, L"Добавить", s_edList ? B_SEL : B_N, IC_ADD, 15, 24, A_WGADDLIST);
    Button(dc, 468, 420, 152, 44, L"Как было", B_N, IC_REFRESH, 15, 24, A_WGUNDO);
    Button(dc, 640, 420, 136, 44, L"Готово", B_PRI, IC_NONE, 16, 0, A_WGDONE);
}

static void ScrHomeEdit(HDC dc)
{
    Shade(0, 0, 800, 480, 64, 64);
    int pages = HomeEditPages();
    s_edPage = ClampI(s_edPage, 0, pages - 1);
    if (s_edList) {
        int ids[kWgMax];
        HomeEditList(dc);
        HomeEditBar(dc, s_edListPage, (WgListIds(ids) + kWgEdPer - 1) / kWgEdPer);
        return;
    }
    T(dc, 24, 36, L"Расстановка виджетов", 20, kText, 700);
    T(dc, 776, 34, s_edMsg ? s_edMsg : L"тяните виджет · угол — размер · × — скрыть", 13, s_edMsg ? kOrange : kMuted,
      400, AL_END, 460);
    HomeEditGrid(dc);
    HomeEditBar(dc, s_edPage, pages);
}
