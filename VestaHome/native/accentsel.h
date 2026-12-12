// accentsel.h - the accent tiles of "Тема" (the user 2026-12-05: a theme's own colour is a tile of its own at the end
// of the list, Марс always the orange). The setting: the paint's place in the table t (n paints), n - the theme's own
// colour (screen.accent=0, and an unknown code or none), n + 1 - one's own, picked on the colour wheel (the user
// 2026-12-11: screen.accent=-1, its colour screen.accentrgb). Plain functions, tested by test_accentsel.
#ifndef ACCENTSEL_H
#define ACCENTSEL_H

#include "vtheme.h"

enum { kAccentOwnCode = -1 };   // screen.accent of one's own colour

// screen.accent's code into the setting: the paint's place, one's own, else n (the theme's own).
static int AccentPick(int code, const VAccent* t, int n)
{
    if (code == kAccentOwnCode)
        return n + 1;
    for (int i = 0; i < n; i++)
        if (t[i].code == code)
            return i;
    return n;
}

// The setting into screen.accent's code: the paint's, one's own - -1, the theme's own - 0.
static int AccentCodeOf(int i, const VAccent* t, int n)
{
    return i >= 0 && i < n ? t[i].code : i == n + 1 ? kAccentOwnCode : 0;
}

// The setting's colour: the paint's, one's own (custom: 0xRRGGBB, -1 never picked - the theme's), else the theme's own.
static COLORREF AccentColorOf(int i, const VAccent* t, int n, COLORREF own, long custom)
{
    if (i == n + 1 && custom >= 0)
        return RGB(custom >> 16 & 255, custom >> 8 & 255, custom & 255);
    return i >= 0 && i < n ? t[i].c : own;
}

// How many tiles: the paints, and the theme's own after them when it is not Марс.
static int AccentTiles(const VAccent* t, int n, COLORREF own)
{
    return own != t[0].c ? n + 1 : n;
}

// The tile shown chosen: the setting's; the theme's own without a tile (it is Марс, the standard) - Марс's; one's own -
// the tile «Свой» after the others.
static int AccentShown(int chosen, const VAccent* t, int n, COLORREF own)
{
    int tiles = AccentTiles(t, n, own);
    if (chosen == n + 1)
        return tiles;
    return chosen == n && tiles == n ? 0 : chosen;
}

// A tile's number (A_ACCENT) into the setting: out of range - the theme's own.
static int AccentArg(int arg, int n)
{
    return arg >= 0 && arg <= n ? arg : n;
}

#endif
