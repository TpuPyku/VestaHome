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
    // what "Обновить" puts (the user 2026-12-08: the navigator added later from the PC program's set)
    Check(UpdGoWhat(1, false, false) == UPDGO_ALL, "a newer VestaHome alone: all");
    Check(UpdGoWhat(1, true, true) == UPDGO_ALL, "a set with a newer VestaHome: all");
    Check(UpdGoWhat(0, true, true) == UPDGO_SET, "a set, its VestaHome the same: only its programs");
    Check(UpdGoWhat(-1, true, true) == UPDGO_SET, "a set, its VestaHome older: only its programs");
    Check(UpdGoWhat(0, true, false) == UPDGO_ALL, "the same, an installer not knowing the set alone: all, as before");
    Check(UpdGoWhat(-1, true, false) == UPDGO_NONE, "older, an installer not knowing the set alone: nothing (no downgrade)");
    Check(UpdGoWhat(0, false, true) == UPDGO_NONE, "the same VestaHome, no set: nothing");
    Check(UpdGoWhat(-1, false, true) == UPDGO_NONE, "an older VestaHome, no set: nothing");
    // opened by itself when a card is put in: not for a set older than mine (vhcan21 17.12: a 14.12 set offered to 16.12)
    Check(UpdAutoOffer(UPDGO_ALL, 1, false), "put in: a newer VestaHome - offered");
    Check(UpdAutoOffer(UPDGO_SET, 0, false), "put in: a set, its VestaHome the same - offered");
    Check(!UpdAutoOffer(UPDGO_SET, -1, false), "put in: a set, its VestaHome older - not offered (by hand still)");
    Check(!UpdAutoOffer(UPDGO_NONE, 1, false), "put in: nothing to put - not offered");
    Check(!UpdAutoOffer(UPDGO_SET, 0, true), "put in again: the same set, VestaHome the same - not offered (VL18)");
    Check(UpdAutoOffer(UPDGO_ALL, 1, true), "put in again: a newer VestaHome - offered");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
