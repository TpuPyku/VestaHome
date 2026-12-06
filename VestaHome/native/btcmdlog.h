// btcmdlog.h: the Bluetooth commands VestaHome gives the proxy, for its log (the user 2026-12-04: the phone's music
// silent, the BT screen "did nothing" - the log showed no key, no answer). Pure, header only (test_btcmdlog).
#ifndef BTCMDLOG_H
#define BTCMDLOG_H

#include <windows.h>
#include <stdio.h>
#include "../../SPIPower/bt/btshm.h"   // BT_CMD_*

enum { BTO_WAIT, BTO_DONE, BTO_PASSED, BTO_LOST };   // a command's outcome so far
enum { kBtCmdLostMs = 3000 };                        // not carried out by then: the proxy did not take it

// The music's and the call's commands by name (as BTProxy.log's "CMD n (NAME)"); others NULL - the number.
static const wchar_t* BtCmdName(int cmd)
{
    static const wchar_t* const names[] = { NULL, L"PLAYPAUSE", L"PLAY", L"PAUSE", L"NEXT", L"PREV", L"MEDIAINFO",
                                            L"PLAYSTATUS", L"AVSTATE", L"FF_PRESS", L"FF_RELEASE", L"REW_PRESS",
                                            L"REW_RELEASE", L"DIAL", L"ANSWER", L"END" };
    return cmd >= 0 && cmd <= BT_CMD_END ? names[cmd] : NULL;
}

// The asks for the track and the play state (every 2 s while the phone's music shows): not logged.
static bool BtCmdQuiet(int cmd)
{
    return cmd >= BT_CMD_MEDIAINFO && cmd <= BT_CMD_AVSTATE;
}

// The command sent as seq at sentTick, the proxy's done count now: BTO_DONE - it was the last carried out (its
// cmdResult is its), BTO_PASSED - a later one too (its result gone), BTO_LOST - not carried out in kBtCmdLostMs.
static int BtCmdOutcome(LONG seq, LONG done, DWORD sentTick, DWORD now)
{
    LONG ahead = (LONG)((DWORD)done - (DWORD)seq);   // (the counts go round)
    if (ahead >= 0)
        return ahead ? BTO_PASSED : BTO_DONE;
    return now - sentTick >= (DWORD)kBtCmdLostMs ? BTO_LOST : BTO_WAIT;
}

#endif
