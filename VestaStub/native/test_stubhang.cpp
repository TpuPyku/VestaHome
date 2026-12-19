// stubhang.h: VestaHome alive but hung - ended after 30 s without an answer, the kills' guard
#include "stubhang.h"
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

// Questions every kHangProbeMs from `from`, n of them unanswered (visible, not busy); the last one's verdict
static bool Unanswered(StubHang* h, unsigned long from, int n)
{
    bool kill = false;
    for (int i = 0; i < n; i++)
        kill = StubHangProbe(h, from + i * kHangProbeMs, true, false, false);
    return kill;
}

static StubHang Fresh()
{
    StubHang h = { 0 };
    StubHangInit(&h);
    return h;
}

int main()
{
    // the wait between the looks
    Check(StubHangWaitMs(false, 0, 60000) == kHangProbeMs, "wait: the start - the question's period");
    Check(StubHangWaitMs(false, 55000, 60000) == 5000, "wait: the minute nearer than a period - up to it");
    Check(StubHangWaitMs(false, 50000, 60000) == kHangProbeMs, "wait: the minute just a period away - the period");
    Check(StubHangWaitMs(false, 61000, 60000) == 0, "wait: the minute past, not marked - at once");
    Check(StubHangWaitMs(true, 900000, 60000) == kHangProbeMs, "wait: lived - the period");

    // hung
    StubHang h = Fresh();
    Check(!Unanswered(&h, 1000, 3), "hang: 20 s without an answer - not yet");
    Check(StubHangProbe(&h, 1000 + 3 * kHangProbeMs, true, false, false), "hang: 30 s without an answer - end it");
    h = Fresh();
    Unanswered(&h, 1000, 3);
    StubHangProbe(&h, 1000 + 3 * kHangProbeMs, true, false, true);
    Check(!Unanswered(&h, 1000 + 4 * kHangProbeMs, 3), "hang: an answer starts the 30 s anew");
    h = Fresh();
    Unanswered(&h, 0xFFFFF000UL, 1);
    Check(StubHangProbe(&h, 0xFFFFF000UL + kHangLimitMs, true, false, false), "hang: the tick counter's wrap");

    // not asked
    h = Fresh();
    bool kill = false;
    for (int i = 0; i < 10; i++)
        kill = kill || StubHangProbe(&h, i * kHangProbeMs, false, false, false);
    Check(!kill, "start: the window never seen visible - its startup, not a hang");
    StubHangProbe(&h, 100000, true, false, true);
    Check(!h.hung && Unanswered(&h, 110000, 4), "start: seen once - asked from then on (hidden later too)");
    h = Fresh();
    Unanswered(&h, 0, 3);
    kill = false;
    for (int i = 3; i < 20; i++)
        kill = kill || StubHangProbe(&h, i * kHangProbeMs, true, true, false);
    Check(!kill && !h.hung, "busy: the installer's mutex - never ended, the row broken");
    Check(!Unanswered(&h, 200000, 3), "busy: over - the 30 s anew");

    // the guard: 3 hang kills within 10 minutes - the stock shell for this boot
    h = Fresh();
    Check(!StubHangKilled(&h, 0) && !StubHangKilled(&h, 100000), "guard: 2 kills - VestaHome again");
    Check(StubHangKilled(&h, 500000), "guard: the 3rd within 10 min - the stock shell");
    h = Fresh();
    StubHangKilled(&h, 0);
    StubHangKilled(&h, 400000);
    Check(!StubHangKilled(&h, kHangKillsWindowMs), "guard: the 3rd 10 min after the 1st - VestaHome again");
    Check(StubHangKilled(&h, kHangKillsWindowMs + 100000), "guard: the oldest dropped - the last 3 within 10 min");
    StubHangInit(&h);
    Check(h.kills == 3, "guard: a new VestaHome keeps the boot's kills");

    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
