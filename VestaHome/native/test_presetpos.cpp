// test_presetpos.cpp - the preset playing and the next one (presetpos.cpp) on the PC (test_presetpos.bat).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "presetpos.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static const int kNone[24] = { 0 };
static const int kDup[24] = { 8750, 8830, 8910, 9030, 9520, 10120, 10170, 10620,      // FM1
                              10340, 10370, 10170, 10340, 10370, 10620, 8750, 8830,   // FM2: FM1's again
                              0, 0, 0, 0, 0, 0, 8750, 0 };                            // FM3

int main()
{
    Check(PresetPlaying(1, 9, kNone) == 9, "FM2's second asked, the MCU says place 1: 9");
    Check(PresetPlaying(3, 9, kNone) == 11, "another place (the wheel, the MCU itself): the same page's");
    Check(PresetPlaying(7, 7, kNone) == 7, "FM1's last: 7");
    Check(PresetPlaying(4, 20, kNone) == 20, "FM3: 20");
    Check(PresetPlaying(2, -1, kNone) == 2, "nothing asked yet: the first page");
    Check(PresetPlaying(-1, 9, kNone) == -1, "none playing (seek): none");
    Check(PresetPlaying(0, 8, kNone) == 8, "FM2's first: 8");
    Check(PresetPlaying(1, 17, kNone) == 17, "FM3's second: 17");
    // FM2 filled with FM1's stations (the user 2026-12-03, the PC demo: a tap on FM2 lit another preset): the MCU
    // names the place of the frequency's first copy - the preset asked for holds it: that one plays
    Check(PresetPlaying(1, 12, kDup) == 12, "FM2's 103.7 (12), the MCU names FM2's first 103.7 (place 1): 12");
    Check(PresetPlaying(7, 13, kDup) == 13, "FM2's 106.2 (13), the MCU names FM1's (place 7): 13, not 15");
    Check(PresetPlaying(0, 14, kDup) == 14, "FM2's 87.5 (14), the MCU names FM1's first (place 0): 14, not 8");
    Check(PresetPlaying(6, 10, kDup) == 10, "FM2's 101.7 (10), FM1's place 6: 10");
    Check(PresetPlaying(3, 12, kDup) == 11, "a place on no page holding the asked one's 103.7 (seek, the wheel): the page's");
    Check(PresetPlaying(5, 0, kDup) == 5, "FM1 asked, another place: FM1's");
    Check(PresetPlaying(6, 0, kDup) == 0, "FM1's first (87.5) asked, the MCU names FM2's copy (place 6): 0");
    Check(PresetPlaying(0, 22, kDup) == 22, "FM3's 87.5 (22) - FM1's place 0 holds it: 22");
    Check(PresetPlaying(2, -1, kDup) == 2, "nothing asked yet: the first page");
    Check(PresetPlaying(-1, 12, kDup) == -1, "none playing: none");
    // FM2 / FM3 asked: the MCU echoes the number itself, 8..23 (HU 2026-11-21: (1, 12) -> 0C, (1, 15) -> 0F; tester
    // 27.11: (1, 8) -> 08) - the widget's arrows took it for none and both went to the first (the user 2026-12-04)
    Check(PresetPlaying(12, 12, kNone) == 12, "FM2's 12 asked, the MCU says 0C: 12");
    Check(PresetPlaying(8, 12, kDup) == 8, "the MCU says 8 (the wheel): FM2's first, not none");
    Check(PresetPlaying(23, -1, kNone) == 23, "FM3's last: 23");
    Check(PresetPlaying(24, 12, kDup) == -1 && PresetPlaying(0xFE, 0, kDup) == -1, "past 23: none");
    {   // the message 0x0907 00 <list> <n>: 1 the presets, 0 the station list's line (00 00 1C, HU 2026-11-27)
        unsigned char pr[4] = { 0, 1, 0x0C, 0 }, li[4] = { 0, 0, 0x1C, 0 }, none[4] = { 0, 1, 0xFF, 0 };
        Check(PresetFromMcu(pr, 3, 12, kNone) == 12, "a preset's message: its number");
        Check(PresetFromMcu(li, 13, 12, kNone) == 13, "the station list's line: the preset playing kept");
        Check(PresetFromMcu(none, 13, 12, kNone) == -1, "FF (seek): none");
    }
    Check(PresetPlaying(1, 16, kDup) == 17, "the asked one empty (0) - an empty place is no copy: the page's");
    Check(PresetNext(7, 1, 8) == 0, "FM1's last, next: its first (round)");
    Check(PresetNext(9, 1, 8) == 10, "FM2: 9 -> 10");
    Check(PresetNext(8, -1, 8) == 15, "FM2's first, back: its last");
    Check(PresetNext(20, -1, 8) == 19, "FM3: 20 -> 19");
    Check(PresetNext(-1, 1, 8) == 0, "none playing: the first");
    Check(PresetNext(2, 1, 3) == 0, "a page of 3 presets: round at 3");
    Check(PresetNext(0, 1, 8) == 1, "the first, next: the second");
    Check(PresetNext(17, 1, 8) == 18, "FM3: 17 -> 18");
    Check(PresetNext(16, 1, 8) == 17, "FM3's first: 16 -> 17");
    Check(PresetNext(9, 1, 3) == 10, "a second page of 3: 9 -> 10");
    {   // what the MCU changed in the presets (the log: who rewrote them)
        int was[8] = { 10120, 0, 9840, 10560, 0, 0, 0, 0 };
        int now[8] = { 10120, 8750, 10470, 10560, 0, 0, 0, 0 };
        wchar_t s[200];
        Check(PresetChanges(was, now, 0, 8, s, 200) == 1 && !wcscmp(s, L"3: 98.40 -> 104.70"),
              "only a known one that changed (an empty one filled is not a change)");
        Check(PresetChanges(was, was, 0, 8, s, 200) == 0 && !s[0], "nothing changed");
        int was2[8] = { 10120, 9840, 0, 0, 0, 0, 0, 0 };
        int now2[8] = { 9000, 9100, 0, 0, 0, 0, 0, 0 };
        Check(PresetChanges(was2, now2, 8, 8, s, 200) == 2 && !wcscmp(s, L"9: 101.20 -> 90.00, 10: 98.40 -> 91.00"),
              "numbered from the message's first (FM2), all of them");
        Check(PresetChanges(was2, now2, 0, 8, s, 12) == 2 && wcslen(s) == 11, "cut to the room, still counted");
        int now3[8] = { 0, 9840, 0, 0, 0, 0, 0, 0 };
        Check(PresetChanges(was2, now3, 0, 8, s, 200) == 1 && !wcscmp(s, L"1: 101.20 -> 0.00"), "a known one cleared");
    }
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
