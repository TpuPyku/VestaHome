// accentsel.h - the accent tiles of "Тема" (the user 2026-12-05: a theme's own colour is a tile of its own at the end
// of the list, Марс always the orange). The setting: the paint's place in the table t (n paints), n - the theme's own
// colour (screen.accent=0, and an unknown code or none). Plain functions, tested by test_accentsel.
#ifndef ACCENTSEL_H
#define ACCENTSEL_H

#include "vtheme.h"

// screen.accent's code into the setting: the paint's place, else n (the theme's own).
static int AccentPick(int code, const VAccent* t, int n)
{
    for (int i = 0; i < n; i++)
        if (t[i].code == code)
            return i;
    return n;
}

// The setting into screen.accent's code: the paint's, the theme's own - 0.
static int AccentCodeOf(int i, const VAccent* t, int n)
{
    return i >= 0 && i < n ? t[i].code : 0;
}

// The setting's colour: the paint's, else the theme's own.
static COLORREF AccentColorOf(int i, const VAccent* t, int n, COLORREF own)
{
    return i >= 0 && i < n ? t[i].c : own;
}

// How many tiles: the paints, and the theme's own after them when it is not Марс.
static int AccentTiles(const VAccent* t, int n, COLORREF own)
{
    return own != t[0].c ? n + 1 : n;
}

// The tile shown chosen: the setting's; the theme's own without a tile (it is Марс, the standard) - Марс's.
static int AccentShown(int chosen, const VAccent* t, int n, COLORREF own)
{
    bool tileless = AccentTiles(t, n, own) == n;
    return chosen == n && tileless ? 0 : chosen;
}

// A tile's number (A_ACCENT) into the setting: out of range - the theme's own.
static int AccentArg(int arg, int n)
{
    return arg >= 0 && arg <= n ? arg : n;
}

#endif
