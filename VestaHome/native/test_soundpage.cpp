// test_soundpage.cpp - soundpage.h on the PC: the MCU's sound pages and the loudness switch.
#include <stdio.h>
#include "soundpage.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

int main()
{
    Check(SndPageNext(0) == 0, "nothing waits: no page");
    Check(SndPageNext(1) == 0xE6 && SndPageNext(4) == 0xE6, "a band: the equalizer's page");
    Check(SndPageNext(SND_LOUD) == 0xE6, "the loudness: the equalizer's page");
    Check(SndPageNext(SND_BAL) == 0xE4, "the balance: its page");
    Check(SndPageNext(SND_LOUD | SND_BAL) == 0xE6, "both: the equalizer's first");
    Check(SndPageBits(0xE6) == 15 && SndPageBits(0xE4) == 16, "what each page takes");
    Check(LoudKey(true) == 0x93 && LoudKey(false) == 0x94, "the shell's keys");
    bool on = false;
    Check(!LoudTake(-1, 0, &on) && !on, "no report yet: ours stays");
    Check(LoudTake(1, 0, &on) && on, "the MCU says on: ours on");
    Check(!LoudTake(1, 0, &on) && on, "the same again: no change");
    Check(!LoudTake(0, SND_LOUD, &on) && on, "ours waits: the page's old state not taken");
    Check(LoudTake(0, SND_BANDS | SND_BAL, &on) && !on, "other values wait: the MCU's taken");
    printf("test_soundpage: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
