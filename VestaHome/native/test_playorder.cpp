// test_playorder.cpp - the repeat modes and the shuffle (playorder.cpp) on the PC (test_playorder.bat).
#include <stdio.h>
#include <string.h>
#include "playorder.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static bool IsPerm(const int* o, int n)   // each of 0..n-1 once
{
    int seen[64];
    memset(seen, 0, sizeof(seen));
    for (int i = 0; i < n; i++) {
        if (o[i] < 0 || o[i] >= n || seen[o[i]])
            return false;
        seen[o[i]] = 1;
    }
    return true;
}

int main()
{
    Check(RepeatNext(RPT_OFF) == RPT_ONE && RepeatNext(RPT_ONE) == RPT_FOLDER && RepeatNext(RPT_FOLDER) == RPT_ALL &&
          RepeatNext(RPT_ALL) == RPT_OFF, "the button: off -> track -> folder -> everything -> off");
    Check(RepeatNext(7) == RPT_OFF, "a stray ini value: off");

    Check(PlayStepOf(2, 5, 1, true, RPT_OFF) == 3, "next in the list");
    Check(PlayStepOf(2, 5, -1, false, RPT_OFF) == 1, "back in the list");
    Check(PlayStepOf(1, 5, -1, false, RPT_ALL) == 0, "back to the first: the first, not the folder before");
    Check(PlayStepOf(4, 5, 1, true, RPT_OFF) == STEP_STOP, "off: the end reached by itself - stop");
    Check(PlayStepOf(4, 5, 1, false, RPT_OFF) == 0, "off: next by hand at the end - round");
    Check(PlayStepOf(0, 5, -1, false, RPT_OFF) == 4, "off: back by hand at the start - round");
    Check(PlayStepOf(2, 5, 1, true, RPT_ONE) == 2, "the track: it ended - again");
    Check(PlayStepOf(2, 5, 1, false, RPT_ONE) == 3, "the track: next by hand - the next one");
    Check(PlayStepOf(4, 5, 1, false, RPT_ONE) == 0, "the track: next by hand at the end - round");
    Check(PlayStepOf(4, 5, 1, true, RPT_FOLDER) == 0, "the folder: the end - its first");
    Check(PlayStepOf(0, 5, -1, false, RPT_FOLDER) == 4, "the folder: back at the start - its last");
    Check(PlayStepOf(4, 5, 1, true, RPT_ALL) == STEP_NEXT_DIR, "everything: the end - the next folder");
    Check(PlayStepOf(4, 5, 1, false, RPT_ALL) == STEP_NEXT_DIR, "everything: next by hand at the end - the next folder");
    Check(PlayStepOf(0, 5, -1, false, RPT_ALL) == STEP_PREV_DIR, "everything: back at the start - the previous folder");
    Check(PlayStepOf(1, 5, 1, true, RPT_ALL) == 2, "everything: inside the folder - the next track");
    Check(PlayStepOf(0, 1, 1, true, RPT_FOLDER) == 0, "the folder of one track: it again");

    int o[40];
    PlayOrderMake(o, 5, 3, false, 1);
    Check(o[0] == 0 && o[3] == 3 && o[4] == 4, "no shuffle: as they are");
    for (unsigned seed = 1; seed < 50; seed++) {
        PlayOrderMake(o, 40, 17, true, seed * 7919);
        if (!IsPerm(o, 40) || o[0] != 17) {
            Check(false, "shuffled: every track once, the one playing first");
            break;
        }
    }
    bool lastMoves = false, secondFirst = true;
    for (unsigned seed = 1; seed < 50; seed++) {
        PlayOrderMake(o, 40, 0, true, seed * 7919);
        lastMoves = lastMoves || o[39] != 39;
        PlayOrderMake(o, 3, 2, true, seed);   // (the one playing found at any place: 1 too)
        secondFirst = secondFirst && o[0] == 2;
    }
    Check(lastMoves, "shuffled: the last track moves too");
    Check(secondFirst, "three tracks, any seed: the one playing first");
    o[5] = 77;
    PlayOrderMake(o, 5, 0, false, 1);
    Check(o[5] == 77, "nothing written past n");
    int a[40], b[40];
    PlayOrderMake(a, 40, 0, true, 12345);
    PlayOrderMake(b, 40, 0, true, 54321);
    Check(memcmp(a, b, sizeof(a)) != 0, "another seed - another order");
    int moved = 0;
    for (int i = 1; i < 40; i++)
        moved += a[i] != i;
    Check(moved > 20, "shuffled for real: most tracks away from their places");
    PlayOrderMake(o, 1, 0, true, 5);
    Check(o[0] == 0, "one track: itself");
    PlayOrderMake(o, 5, 9, true, 5);
    Check(IsPerm(o, 5), "first out of the list: still all once");
    PlayOrderMake(o, 5, 2, true, 99);
    o[5] = 7;
    Check(PlayOrderFind(o, 5, o[3]) == 3 && PlayOrderFind(o, 5, o[0]) == 0 && PlayOrderFind(o, 5, 7) == -1,
          "the place of a track; none (not looked past n)");

    printf("test_playorder: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
