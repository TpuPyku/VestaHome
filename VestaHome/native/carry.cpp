// carry.cpp - see carry.h
#include <string.h>
#include "carry.h"

static int EdgeOf(int x, int lo, int hi)
{
    return x < lo + kEdgeZone ? -1 : x > hi - kEdgeZone ? 1 : 0;
}

void EdgeTurnStart(EdgeTurn* e, int x, int lo, int hi)
{
    e->dir = 0;
    e->due = 0;
    e->out = !EdgeOf(x, lo, hi);
}

int EdgeTurnAt(EdgeTurn* e, int x, int lo, int hi, unsigned long now)
{
    int dir = EdgeOf(x, lo, hi);
    if (!dir)
        e->out = true;
    if (!e->out)
        return 0;
    if (dir != e->dir) {
        e->dir = dir;
        e->due = now + kEdgeFirstMs;
        return 0;
    }
    if (!dir || (long)(now - e->due) < 0)
        return 0;
    e->due = now + kEdgeNextMs;
    return dir;
}

static int Cell(int p, int origin, int step, int count)
{
    int i = p < origin ? 0 : (p - origin) / step;
    return i >= count ? count - 1 : i;
}

int SlotAt(int x, int y, int x0, int y0, int stepX, int stepY, int page, int count)
{
    int i = (page * kSlotRows + Cell(y, y0, stepY, kSlotRows)) * kSlotCols + Cell(x, x0, stepX, kSlotCols);
    return i >= count ? count - 1 : i;
}

void ItemMove(void* list, size_t size, int from, int to)
{
    char* p = (char*)list;
    int step = from < to ? 1 : -1;
    for (int i = from; i != to; i += step)      // (neighbours exchanged: no memory for a whole item)
        for (size_t k = 0; k < size; k++) {
            char c = p[i * size + k];
            p[i * size + k] = p[(i + step) * size + k];
            p[(i + step) * size + k] = c;
        }
}
