// vidseek.cpp - where a video seek goes (vidseek.h).
#include "vidseek.h"

static double Within(double t, double len)   // 0 .. len - the room
{
    if (t > len - VID_END_ROOM)
        t = len - VID_END_ROOM;
    return t > 0 ? t : 0;
}

double VidSeekBar(double len, int k, int n)
{
    return len > 0 ? Within(len * k / n, len) : -1;
}

double VidSeekStep(double len, double pos, int s)
{
    return len > 0 ? Within(pos + s, len) : -1;
}

int VidBarK(int x, int x0, int w)
{
    int k = x - x0;
    return k < 0 ? 0 : k > w ? w : k;
}

int VidParkStep(bool wnd, bool open, bool show, bool parked)
{
    if (show && parked)
        return VPS_UNPARK;
    return wnd && open && !show && !parked ? VPS_PARK : VPS_NONE;
}
