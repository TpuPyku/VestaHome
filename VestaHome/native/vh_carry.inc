// vh_carry.inc - part of home.cpp (included there, in order): what a widget being arranged (vh_homegrid.inc) and a
// shortcut of "Приложения" (vh_apps.inc) carried by the finger have in common: held at the screen's edge it turns the
// page (the user 2026-12-29), the edges' arrows. The rules: carry.cpp; the timer's tick: home.cpp CarryTick.

enum { TIMER_CARRY = 57, kCarryTickMs = 100 };
static EdgeTurn s_edge;

static void CarryStart()   // (by a timer: a finger held still at the edge sends no moves)
{
    EdgeTurnStart(&s_edge);
    SetTimer(s_wnd, TIMER_CARRY, kCarryTickMs, NULL);
}

static void CarryArrow(HDC dc, int x, int y, Icon ic, bool lit)
{
    R(dc, x, y, 34, 120, 14, lit ? kOrange : kPanel2, lit ? CLR_INVALID : kOrange);
    Ico(dc, ic, x + 5, y + 48, 24, lit ? kInk : kOrange);
}

// The arrows at the edges (left: right of the bar on the left) where there is a page to turn to.
static void CarryArrows(HDC dc, int left, int y, int page, int pages)
{
    if (page > 0)
        CarryArrow(dc, left + 2, y, IC_BACK, s_edge.dir < 0);
    if (page < pages - 1)
        CarryArrow(dc, 764, y, IC_NEXT, s_edge.dir > 0);
}
