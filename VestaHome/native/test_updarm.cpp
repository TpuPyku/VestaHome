// test_updarm.cpp - "Обновить": what the installer's answer to vh-arm leads to (updarm.h) on the PC (test_updarm.bat).
#include <stdio.h>
#include "updarm.h"

static int s_checks, s_failed;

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
    Check(UpdArmWhat(true, true, 0) == UPDARM_ARMED, "0: armed - the boot install, the card stays in");
    Check(UpdArmWhat(true, true, 1) == UPDARM_SILENT, "1: the same loaders - the silent update");
    Check(UpdArmWhat(true, true, 2) == UPDARM_SILENT_ONLY, "2: not armed - the silent update, the loaders not");
    Check(UpdArmWhat(true, true, 259) == UPDARM_SILENT_ONLY, "another code (an older installer) - as not armed");
    Check(UpdArmWhat(false, false, 0) == UPDARM_SILENT_ONLY, "not started - as not armed");
    Check(UpdArmWhat(true, false, 0) == UPDARM_UNKNOWN, "still running - not known: nothing more");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
