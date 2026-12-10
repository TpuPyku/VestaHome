// test_saverdark.cpp - the saver "black" (saverdark.cpp) on the PC (test_saverdark.bat).
#include <windows.h>
#include <stdio.h>
#include "saverdark.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

int main()
{
    Check(SaverDarkWanted(true, true, false, false, kSaverDarkMs), "dark: the black saver, its moment passed");
    Check(!SaverDarkWanted(true, true, false, false, kSaverDarkMs - 1), "lit: the black saver just came");
    Check(!SaverDarkWanted(false, true, false, false, 60000), "lit: no saver");
    Check(!SaverDarkWanted(true, false, false, false, 60000), "lit: the saver of the clock or a picture");
    Check(!SaverDarkWanted(true, true, true, false, 60000), "lit: the rear camera");
    Check(!SaverDarkWanted(true, true, false, true, 60000), "lit: a call");
    // the idle minutes counted afresh (the tester 2026-12-10: a 10 min call, the black saver at its end at once - the
    // screen dark, lit again only by the knob): never counted yet, VestaHome back in front, a call goes on
    Check(SaverIdleRestart(true, false, false), "afresh: never counted");
    Check(SaverIdleRestart(false, true, false), "afresh: back in front");
    Check(SaverIdleRestart(false, false, true), "afresh: a call goes on - talking is use");
    Check(!SaverIdleRestart(false, false, false), "counted on: idle, in front, no call");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
