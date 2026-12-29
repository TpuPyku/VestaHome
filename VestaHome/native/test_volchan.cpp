// test_volchan.cpp - which volume is shown (volchan.h) on the PC (test_volchan.bat); the messages as in the units' logs.
#include <stdio.h>
#include "volchan.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static bool InCall(const VolChan& c) { return VolChanPhone(c, true, true, false); }

int main()
{
    VolChan c = { -1, false };
    Check(!InCall(c), "nothing told: the source's");
    Check(!VolChanTake(&c, 0, 7) && !InCall(c), "the source's level: not ours to tell, the source's shown");
    Check(!VolChanTake(&c, 2, 9) && !VolChanTake(&c, 9, 6) && !VolChanTake(&c, 10, 6), "the navigator, the start, TA: nothing");
    Check(!c.inPhone && c.phone == -1, "... and nothing kept");
    Check(VolChanTake(&c, 1, 8), "a ring: the phone's channel");
    Check(InCall(c) && c.phone == 8, "the phone's level shown");
    Check(!VolChanTake(&c, 1, 8), "the same again: nothing");
    Check(VolChanTake(&c, 1, 9) && c.phone == 9, "the knob in the call");
    Check(!VolChanTake(&c, 2, 5) && InCall(c), "the navigator in the call: still the phone's");
    Check(!VolChanPhone(c, true, true, true), "the sound given to the phone: the source's");
    Check(!VolChanPhone(c, true, false, false), "no call, the channel not ended: the source's");
    Check(VolChanPhone(c, false, false, false), "the phone's state not known: as the MCU says");
    Check(VolChanTake(&c, 0, 7), "the call over: told though the source's level is the one before");
    Check(!InCall(c), "the source's again");
    Check(VolChanTake(&c, 1, 9) && InCall(c), "the next call, the same level: shown");
    VolChan z = { -1, false };
    Check(VolChanTake(&z, 1, 0) && InCall(z), "the phone turned down to 0");
    printf("test_volchan: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
