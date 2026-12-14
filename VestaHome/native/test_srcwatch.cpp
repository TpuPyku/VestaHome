// srcwatch.h: a change of the MCU's source - ours (we asked for that source a moment ago) or the user's (MODE).
#include "srcwatch.h"
#include <stdio.h>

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
    const unsigned radio = SrcBit(0), media = SrcBit(6) | SrcBit(7);
    // the sound pages' way (EQ, balance) waits for another main-menu key on its way (the user 2026-12-14: from a
    // settings page straight to the radio - its key must not be overwritten by the settings' one)
    Check(SoundMenuFree(0, 0x13), "sound: no key on its way - may go");
    Check(SoundMenuFree(0x13, 0x13), "sound: its own settings key on its way - goes on");
    Check(!SoundMenuFree(0x7F, 0x13) && !SoundMenuFree(0x84, 0x13), "sound: the radio's / BT's key on its way - waits");
    Check(SrcOurs(1000, 1000 - 3000, radio, 0), "the radio asked 3 s ago, the radio came - ours");
    Check(!SrcOurs(1000 + 7000, 1000, radio, 0), "after the window - not ours");
    Check(!SrcOurs(5000, 1000, radio, 7), "the radio asked 4 s ago, the media came - MODE (HU 2026-11-14-3)");
    Check(SrcOurs(3000, 1000, media, 7) && SrcOurs(3000, 1000, media, 6), "the media asked - 6 or 7 ours");
    Check(!SrcOurs(3000, 1000, media, 9), "the media asked, Bluetooth came - not ours");
    Check(SrcOurs(3000, 1000, kSrcAny, 3), "any asked (AUX: its number unknown) - ours");
    Check(!SrcOurs(3000, 0, radio, 0), "nothing asked yet - not ours");
    Check(SrcBit(-1) == 0 && SrcBit(40) == 0, "a source out of range - no bit");
    // MODE from one media to the other (the SD card 6 <-> the USB disk 7) while our player plays both: nothing heard
    // changes - passed on (the user 2026-12-14, VL11: from the USB music to Bluetooth on the second press)
    Check(SrcMediaHop(6, 7, false, true) && SrcMediaHop(7, 6, false, true), "media to media by MODE, ours playing - hop");
    Check(!SrcMediaHop(6, 7, true, true), "asked by us - no hop");
    Check(!SrcMediaHop(6, 7, false, false), "our player not playing - no hop (the shell's own player may be meant)");
    Check(!SrcMediaHop(6, 9, false, true) && !SrcMediaHop(0, 6, false, true) && !SrcMediaHop(7, 7, false, true) &&
          !SrcMediaHop(-2, 7, false, true), "not media to the other media - no hop");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
