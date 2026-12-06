// playorder.cpp - the repeat modes and the shuffle (playorder.h).
#include "playorder.h"

int RepeatNext(int mode)
{
    switch (mode) {
    case RPT_OFF:    return RPT_ONE;
    case RPT_ONE:    return RPT_FOLDER;
    case RPT_FOLDER: return RPT_ALL;
    default:         return RPT_OFF;
    }
}

// Past the list's end (dir +1) or start (-1): everything - the folder beyond; the end reached by itself with the
// repeat off - stop; otherwise round.
static int PastEnd(int n, int dir, bool automatic, int mode)
{
    if (mode == RPT_ALL)
        return dir > 0 ? STEP_NEXT_DIR : STEP_PREV_DIR;
    if (mode == RPT_OFF && automatic)
        return STEP_STOP;
    return dir > 0 ? 0 : n - 1;
}

int PlayStepOf(int pos, int n, int dir, bool automatic, int mode)
{
    if (automatic && mode == RPT_ONE)
        return pos;
    int i = pos + dir;
    if (i >= 0 && i < n)
        return i;
    return PastEnd(n, dir, automatic, mode);
}

void PlayOrderMake(int* order, int n, int first, bool shuffle, unsigned seed)
{
    for (int i = 0; i < n; i++)
        order[i] = i;
    if (!shuffle || n < 2)
        return;
    unsigned r = seed | 1;
    for (int i = n - 1; i > 0; i--) {   // Fisher-Yates
        r = r * 1103515245u + 12345u;
        int j = (int)((r >> 8) % (unsigned)(i + 1));
        int t = order[i];
        order[i] = order[j];
        order[j] = t;
    }
    int at = PlayOrderFind(order, n, first);   // the one playing to the front
    if (at > 0) {
        order[at] = order[0];
        order[0] = first;
    }
}

int PlayOrderFind(const int* order, int n, int i)
{
    for (int k = 0; k < n; k++)
        if (order[k] == i)
            return k;
    return -1;
}
