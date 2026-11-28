// vidseek.cpp - where a video seek goes (vidseek.h).
#include "vidseek.h"

static double Within(double t, double len)   // 0 .. len - the room (len not known: only not below 0)
{
    if (len > 0 && t > len - VID_END_ROOM)
        t = len - VID_END_ROOM;
    return t > 0 ? t : 0;
}

double VidSeekBar(double len, int k, int n)
{
    return len > 0 ? Within(len * k / n, len) : -1;
}

double VidSeekJump(double pos, double len, double step)
{
    return Within(pos + step, len);
}
