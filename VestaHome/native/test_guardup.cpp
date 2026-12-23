// test_guardup.cpp - when the guard raises the started program's windows (guardup.h), on the PC.
#include <stdio.h>
#include "guardup.h"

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
    Check(GuardRaises(false, false, false, false), "the stock shell in front: raised over it");
    Check(GuardRaises(false, false, true, false), "the program itself in front: its new dialog raised");
    Check(GuardRaises(false, false, true, true), "the program is an add-on too (OSMapsCE), in front: its dialog raised");
    Check(!GuardRaises(false, false, false, true), "another add-on's screen in front (BoomboxCE over OSMapsCE): not");
    Check(!GuardRaises(true, false, false, false), "VestaHome in front: not");
    Check(!GuardRaises(true, false, false, true), "VestaHome in front, whatever else: not");
    Check(!GuardRaises(false, true, true, false), "the rear camera: not, even the program in front");
    Check(!GuardRaises(false, true, false, false), "the rear camera over the shell: not");
    printf("guardup: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
