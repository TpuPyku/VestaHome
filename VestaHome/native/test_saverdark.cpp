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
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
