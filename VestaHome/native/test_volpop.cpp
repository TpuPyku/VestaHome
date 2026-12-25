// test_volpop.cpp - when the volume's small window comes by itself (volpop.h) on the PC (test_volpop.bat).
#include <stdio.h>
#include "volpop.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static VolPop Known()   // level 14, not muted, the radio, long since
{
    VolPop p = { 14, 0, 0, 0, true };
    return p;
}

static void First()
{
    VolPop p = { 0, 0, 0, 0, false };
    Check(!VolPopStep(&p, 14, 0, 0, false, 100000), "the first level: only kept");
    Check(!VolPopStep(&p, 14, 0, 0, false, 200000), "the same again: nothing");
    Check(VolPopStep(&p, 15, 0, 0, false, 200100), "the knob: shown");
    VolPop q = { 0, 0, 0, 0, false };
    VolPopStep(&q, 14, 0, 0, false, 100000);
    Check(!VolPopStep(&q, 10, 0, 0, false, 100000 + kVolPopSrcMs - 1), "just after the first: the start's own");
}

static void Moves()
{
    VolPop p = Known();
    Check(VolPopStep(&p, 13, 0, 0, false, 50000), "down: shown");
    Check(VolPopStep(&p, 13, 1, 0, false, 50100), "muted: shown");
    Check(VolPopStep(&p, 13, 0, 0, false, 50200), "the sound back: shown");
    Check(!VolPopStep(&p, 13, 0, 0, false, 50300), "nothing changed: not");
}

static void Quiet()
{
    VolPop p = Known();
    Check(!VolPopStep(&p, 16, 0, 0, true, 50000), "the bar seen: not");
    Check(!VolPopStep(&p, 16, 0, 0, false, 50100), "the bar gone, the level the same: an old change is not shown");
    Check(VolPopStep(&p, 17, 0, 0, false, 50200), "the next change: shown");
}

static void Source()
{
    VolPop p = Known();
    Check(!VolPopStep(&p, 20, 0, 6, false, 50000), "another source with its own level: not");
    Check(!VolPopStep(&p, 22, 0, 6, false, 50000 + kVolPopSrcMs - 1), "its level a moment later: not");
    Check(VolPopStep(&p, 23, 0, 6, false, 50000 + kVolPopSrcMs), "then the knob: shown");
}

int main()
{
    First();
    Moves();
    Quiet();
    Source();
    printf("test_volpop: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
