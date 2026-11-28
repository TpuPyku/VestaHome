// areasig.cpp - a rectangle of the back buffer as one number (areasig.h).
#include "areasig.h"

unsigned AreaSig(const unsigned long* bits, int stride, int height, int l, int t, int r, int b)
{
    unsigned h = 2166136261u;   // FNV-1a, a pixel at a time
    for (int y = t; y < b; y++) {
        const unsigned long* p = bits + (height - 1 - y) * stride;
        for (int x = l; x < r; x++)
            h = (h ^ (unsigned)p[x]) * 16777619u;
    }
    return h;
}
