// test_accentsel.cpp - accentsel.h: the accent tiles of "Тема", the theme's own colour after the paints
// (test_accentsel.bat).
#include <stdio.h>
#include "accentsel.h"

static int s_failed, s_checks;
static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static const VAccent kT[3] = { { 130, L"Марс", RGB(1, 1, 1) }, { 195, L"Сердолик", RGB(2, 2, 2) },
                               { 691, L"Ледниковый", RGB(3, 3, 3) } };

int main()
{
    Check(AccentPick(130, kT, 3) == 0 && AccentPick(691, kT, 3) == 2, "pick: a paint's place");
    Check(AccentPick(0, kT, 3) == 3, "pick: 0 - the theme's own (after the paints)");
    Check(AccentPick(999, kT, 3) == 3 && AccentPick(-5, kT, 3) == 3, "pick: unknown - the theme's own");
    Check(AccentPick(kT[2].code, kT, 2) == 2, "pick: only the first n paints");
    Check(AccentPick(kAccentOwnCode, kT, 3) == 4, "pick: -1 - one's own colour (after the theme's)");
    Check(AccentCodeOf(0, kT, 3) == 130 && AccentCodeOf(2, kT, 3) == 691, "code: a paint's");
    Check(AccentCodeOf(3, kT, 3) == 0, "code: the theme's own - 0");
    Check(AccentCodeOf(4, kT, 3) == kAccentOwnCode && AccentCodeOf(5, kT, 3) == 0, "code: one's own - -1, past it - 0");
    Check(AccentPick(AccentCodeOf(4, kT, 3), kT, 3) == 4, "code: one's own back and forth");
    Check(AccentCodeOf(AccentPick(195, kT, 3), kT, 3) == 195 && AccentCodeOf(AccentPick(0, kT, 3), kT, 3) == 0,
          "code: back and forth");
    COLORREF own = RGB(9, 9, 9);
    Check(AccentColorOf(0, kT, 3, own, -1) == RGB(1, 1, 1), "colour: Марс is its own paint, not the theme's");
    Check(AccentColorOf(1, kT, 3, own, -1) == RGB(2, 2, 2), "colour: a paint");
    Check(AccentColorOf(3, kT, 3, own, 0x40C8FF) == own, "colour: the theme's own");
    Check(AccentColorOf(-1, kT, 3, own, 0x40C8FF) == own && AccentColorOf(5, kT, 3, own, 0x40C8FF) == own, "colour: out of range - own");
    Check(AccentColorOf(4, kT, 3, own, 0x40C8FF) == RGB(0x40, 0xC8, 0xFF), "colour: one's own - the picked (0xRRGGBB)");
    Check(AccentColorOf(4, kT, 3, own, -1) == own, "colour: one's own never picked - the theme's");
    Check(AccentColorOf(4, kT, 3, own, 0) == RGB(0, 0, 0), "colour: one's own black - black");
    Check(AccentTiles(kT, 3, RGB(9, 9, 9)) == 4, "tiles: a theme of its own colour - one more");
    Check(AccentTiles(kT, 3, RGB(1, 1, 1)) == 3, "tiles: the theme's colour is Марс - none more");
    Check(AccentShown(3, kT, 3, RGB(1, 1, 1)) == 0, "shown: the own one that is Марс - on Марс's tile");
    Check(AccentShown(3, kT, 3, RGB(9, 9, 9)) == 3, "shown: the own one of its colour - its tile");
    Check(AccentShown(1, kT, 3, RGB(1, 1, 1)) == 1 && AccentShown(0, kT, 3, RGB(9, 9, 9)) == 0, "shown: a paint");
    Check(AccentShown(4, kT, 3, RGB(9, 9, 9)) == 4 && AccentShown(4, kT, 3, RGB(1, 1, 1)) == 3,
          "shown: one's own - the tile after the others (the theme's own one there or not)");
    Check(AccentArg(0, 3) == 0 && AccentArg(2, 3) == 2 && AccentArg(3, 3) == 3, "arg: a tile");
    Check(AccentArg(-1, 3) == 3 && AccentArg(4, 3) == 3, "arg: out of range - the theme's own");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
