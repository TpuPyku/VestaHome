// saverink.h - the screen saver's text colours (the user 2026-11-26: at night in full darkness the clock dazzled):
// at night each channel at 40 %, by day as they are.
#pragma once
#include <windows.h>

inline COLORREF SaverInk(COLORREF c, int pct)
{
    int k = 100 - pct;
    return RGB(GetRValue(c) * k / 100, GetGValue(c) * k / 100, GetBValue(c) * k / 100);
}
