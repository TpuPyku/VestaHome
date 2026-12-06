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
    Check(AccentPick(999, kT, 3) == 3 && AccentPick(-1, kT, 3) == 3, "pick: unknown - the theme's own");
    Check(AccentCodeOf(0, kT, 3) == 130 && AccentCodeOf(2, kT, 3) == 691, "code: a paint's");
    Check(AccentCodeOf(3, kT, 3) == 0, "code: the theme's own - 0");
    Check(AccentCodeOf(AccentPick(195, kT, 3), kT, 3) == 195 && AccentCodeOf(AccentPick(0, kT, 3), kT, 3) == 0,
          "code: back and forth");
    COLORREF own = RGB(9, 9, 9);
    Check(AccentColorOf(0, kT, 3, own) == RGB(1, 1, 1), "colour: Марс is its own paint, not the theme's");
    Check(AccentColorOf(1, kT, 3, own) == RGB(2, 2, 2), "colour: a paint");
    Check(AccentColorOf(3, kT, 3, own) == own, "colour: the theme's own");
    Check(AccentColorOf(-1, kT, 3, own) == own && AccentColorOf(4, kT, 3, own) == own, "colour: out of range - own");
    Check(AccentTiles(kT, 3, RGB(9, 9, 9)) == 4, "tiles: a theme of its own colour - one more");
    Check(AccentTiles(kT, 3, RGB(1, 1, 1)) == 3, "tiles: the theme's colour is Марс - none more");
    Check(AccentShown(3, kT, 3, RGB(1, 1, 1)) == 0, "shown: the own one that is Марс - on Марс's tile");
    Check(AccentShown(3, kT, 3, RGB(9, 9, 9)) == 3, "shown: the own one of its colour - its tile");
    Check(AccentShown(1, kT, 3, RGB(1, 1, 1)) == 1 && AccentShown(0, kT, 3, RGB(9, 9, 9)) == 0, "shown: a paint");
    Check(AccentArg(0, 3) == 0 && AccentArg(2, 3) == 2 && AccentArg(3, 3) == 3, "arg: a tile");
    Check(AccentArg(-1, 3) == 3 && AccentArg(4, 3) == 3, "arg: out of range - the theme's own");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
