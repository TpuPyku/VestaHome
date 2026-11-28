// zonepart.cpp - see zonepart.h.
#include "zonepart.h"

bool ZoneSame(const RECT* was, int x, int y, int w, int h)
{
    return was && was->left == x && was->top == y && was->right == x + w && was->bottom == y + h;
}

void ZoneClip(RECT* rc, const RECT* view)
{
    rc->top = rc->top < view->top ? view->top : rc->top;
    rc->bottom = rc->bottom > view->bottom ? view->bottom : rc->bottom;
    if (rc->bottom < rc->top)
        rc->bottom = rc->top;
}
