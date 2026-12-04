// test_btcmdlog.cpp - the Bluetooth commands' log (btcmdlog.h) on the PC (test_btcmdlog.bat).
#include "btcmdlog.h"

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
    Check(!wcscmp(BtCmdName(BT_CMD_PLAYPAUSE), L"PLAYPAUSE") && !wcscmp(BtCmdName(BT_CMD_NEXT), L"NEXT") &&
          !wcscmp(BtCmdName(BT_CMD_END), L"END"), "the music's and the call's commands by name");
    Check(BtCmdName(BT_CMD_NONE) == NULL && BtCmdName(BT_CMD_END + 1) == NULL && BtCmdName(-1) == NULL,
          "others: no name (the number is logged)");
    Check(BtCmdQuiet(BT_CMD_MEDIAINFO) && BtCmdQuiet(BT_CMD_PLAYSTATUS) && BtCmdQuiet(BT_CMD_AVSTATE),
          "the asks every 2 s: not logged");
    Check(!BtCmdQuiet(BT_CMD_PLAY) && !BtCmdQuiet(BT_CMD_PREV) && !BtCmdQuiet(BT_CMD_AVSTATE + 1) &&
          !BtCmdQuiet(BT_CMD_MEDIAINFO - 1), "the keys: logged");

    Check(BtCmdOutcome(5, 4, 1000, 1500) == BTO_WAIT, "not carried out yet, 0.5 s: wait");
    Check(BtCmdOutcome(5, 5, 1000, 1200) == BTO_DONE, "carried out, the last one: its result");
    Check(BtCmdOutcome(5, 6, 1000, 1200) == BTO_PASSED, "a later one carried out too: done, its result gone");
    Check(BtCmdOutcome(5, 4, 1000, 1000 + kBtCmdLostMs) == BTO_LOST, "not carried out in 3 s: lost");
    Check(BtCmdOutcome(5, 4, 1000, 999 + kBtCmdLostMs) == BTO_WAIT, "just under 3 s: still wait");
    Check(BtCmdOutcome(5, 5, 1000, 1000 + 10 * kBtCmdLostMs) == BTO_DONE, "carried out, seen late: done");
    Check(BtCmdOutcome((LONG)0x80000000, 0x7FFFFFFF, 0xFFFFFF00, 0x100) == BTO_WAIT, "the tick and the count round: still wait");

    printf("test_btcmdlog: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
