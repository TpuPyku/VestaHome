// vh_carry.inc - part of home.cpp (included there, in order): what a widget being arranged (vh_homegrid.inc) and a
// shortcut of "Приложения" (vh_apps.inc) carried by the finger have in common: held at the screen's edge it turns the
// page (the user 2026-12-29), the edges' arrows. The rules: carry.cpp; the timer's tick: home.cpp CarryTick.

enum { TIMER_CARRY = 57, kCarryTickMs = 100 };
static EdgeTurn s_edge;
static int s_carryX, s_carryY;   // where the last frame drew it

static int s_carryLeft;   // the pages' left edge (right of the bar on the left)

static void CarryStart(int left)   // (by a timer: a finger held still at the edge sends no moves)
{
    s_carryLeft = left;
    EdgeTurnStart(&s_edge, s_vt.px, left, 800);
    s_carryX = s_carryY = -100;
    SetTimer(s_wnd, TIMER_CARRY, kCarryTickMs, NULL);
}

static bool CarryMoved()   // the finger went on enough for another frame
{
    if (abs(s_vt.x - s_carryX) < 3 && abs(s_vt.y - s_carryY) < 3)
        return false;
    s_carryX = s_vt.x;
    s_carryY = s_vt.y;
    return true;
}

static void CarryArrow(HDC dc, int x, int y, Icon ic, bool lit)
{
    R(dc, x, y, 34, 120, 14, lit ? kOrange : kPanel2, lit ? CLR_INVALID : kOrange);
    Ico(dc, ic, x + 5, y + 48, 24, lit ? kInk : kOrange);
}

// The arrows at the edges where there is a page to turn to.
static void CarryArrows(HDC dc, int y, int page, int pages)
{
    if (page > 0)
        CarryArrow(dc, s_carryLeft + 2, y, IC_BACK, s_edge.dir < 0);
    if (page < pages - 1)
        CarryArrow(dc, 764, y, IC_NEXT, s_edge.dir > 0);
}
