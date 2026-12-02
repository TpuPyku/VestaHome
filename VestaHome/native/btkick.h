// btkick.h: the phone's music sink shaken awake (the BT proxy's BT_CMD_AUDIOKICK: Av_Mute(1), ~200 ms, Av_Mute(0)).
// Field log VL6 (2026-12-02): the car started in reverse, the phone's A2DP came during it, the start's play
// (Av_Mute(0) + Av_Play) went 5 s before the stream was live - the track ran, the MCU on Bluetooth, no sound till a
// reboot. The SDK's Av_Mute acts only on a live sink (Ghidra, PROJECT.md): so a shake once the stream is live, after
// the start's play and after each reverse. Pure, header only (test_btkick).
#ifndef BTKICK_H
#define BTKICK_H

#include <windows.h>
#include <stdio.h>
#include "../../SPIPower/bt/btshm.h"   // BtState: the proxy's state

enum { BTK_NONE, BTK_START, BTK_REVERSE };   // why a shake is waited for
enum { kBtKickWaitMs = 30000,                 // the stream not live by then: given up
       kBtKickSettleMs = 1500 };              // the stream live this long first (its sink set up)

struct BtKick {
    int   why;     // BTK_*: a shake waited for (BTK_NONE: none)
    DWORD since;   // when it was asked
};

// A reason seen at now: the start's play sent (BTK_START) / a reverse ended (BTK_REVERSE); a later one replaces the
// earlier - one shake does for both.
static void BtKickArm(BtKick* k, int why, DWORD now)
{
    k->why = why;
    k->since = now;
}

// Each tick: the shake due now - its reason (cleared); waited past kBtKickWaitMs - minus its reason (cleared); else 0.
// av: the A2DP state (2 streaming), avAge: ms since it last changed, src: the MCU's source (9 Bluetooth), call: a
// phone call going on (the SDK mutes the sink itself then).
static int BtKickDue(BtKick* k, DWORD now, int av, DWORD avAge, int src, bool call)
{
    int why = k->why;
    if (why == BTK_NONE)
        return 0;
    if (av == 2 && avAge >= kBtKickSettleMs && src == 9 && !call) {
        k->why = BTK_NONE;
        return why;
    }
    if (now - k->since > kBtKickWaitMs) {
        k->why = BTK_NONE;
        return -why;
    }
    return 0;
}

// VestaHome's tick: BtKickDue on the proxy's state bt (got: read; false - no proxy), a call on either line or the
// hands-free sound on counted as a call. line (cap): what to log - the shake, or its giving up; empty: nothing.
// True: shake now (BT_CMD_AUDIOKICK).
static bool BtKickStep(BtKick* k, DWORD now, bool got, const BtState* bt, int src, wchar_t* line, int cap)
{
    line[0] = 0;
    if (!got)
        return false;
    bool call = bt->call[0] != BT_CALL_NONE || bt->call[1] != BT_CALL_NONE || bt->hfAudio == 1;
    int due = BtKickDue(k, now, bt->av, now - bt->avTick, src, call);
    if (!due)
        return false;
    _snwprintf(line, cap, due > 0 ? L"BT-звук: встряска (причина: %s): телефон %d/%d, источник %d, звонок %d"
               : L"BT-звук: встряски не было за 30 с (причина: %s): телефон %d/%d, источник %d, звонок %d",
               due == BTK_START || due == -BTK_START ? L"запуск" : L"задний ход", bt->av, bt->playing, src,
               call ? 1 : 0);
    line[cap - 1] = 0;
    return due > 0;
}

#endif
