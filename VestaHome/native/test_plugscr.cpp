// test_plugscr.cpp - an add-on screen's pages and full-text window (plugscr.cpp) on the PC (test_plugscr.bat).
#include <stdio.h>
#include <wchar.h>
#include "plugscr.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void Shown()
{
    Check(PlugPageShown(2, 30, 12) == 2, "the page kept: 30 items, 12 a page - the third shown");
    Check(PlugPageShown(2, 24, 12) == 1, "the screen got shorter (2 pages): its last one");
    Check(PlugPageShown(1, 13, 12) == 1, "13 items: the second page holds the 13th");
    Check(PlugPageShown(1, 12, 12) == 0, "12 items: one page");
    Check(PlugPageShown(3, 0, 12) == 0, "no items yet (screen.clear): the first");
    Check(PlugPageShown(-1, 30, 6) == 0, "a page below the first (page=-1 from an add-on): the first");
}

static void Turn()
{
    Check(PlugPageTurn(0, 1, 30, 12) == 1, "next");
    Check(PlugPageTurn(1, -1, 30, 12) == 0, "back");
    Check(PlugPageTurn(0, -1, 30, 12) == 0, "no page before the first");
    Check(PlugPageTurn(2, 1, 30, 12) == 2, "no page after the last");
    Check(PlugPageTurn(5, -1, 30, 12) == 1, "from the page shown (the last, 2), not the kept 5");
}

static void Text()
{
    Check(PlugOwnTap(L"button") && PlugOwnTap(L"row") && PlugOwnTap(L"text"), "button, row, text: their own tap");
    Check(!PlugOwnTap(L"value") && !PlugOwnTap(L"toggle") && !PlugOwnTap(L"seg") && !PlugOwnTap(L"stepper"),
          "value, toggle, seg, stepper: the row itself has none (the full text there)");
    Check(!PlugOwnTap(L"gauge"), "an unknown type is drawn as a value: none");
    Check(PlugValueIsText(L"value") && PlugValueIsText(L"stepper") && PlugValueIsText(L"gauge"),
          "a value's, a stepper's value: text");
    Check(!PlugValueIsText(L"toggle") && !PlugValueIsText(L"seg"), "a switch's 0/1, a seg's index: not text");
}

int main()
{
    Shown();
    Turn();
    Text();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
