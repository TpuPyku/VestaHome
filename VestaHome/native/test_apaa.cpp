// apaa.h: the access point for wireless Android Auto - raised at the phone's request, down a minute after it is gone.
#include "apaa.h"
#include <stdio.h>
#include <string.h>

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void TestAsk()
{
    ApAa a;
    memset(&a, 0, sizeof(a));
    Check(ApAaAsk(&a, true, false, false, 1000) == APAA_REFUSED && !a.held, "the setting off - refused");
    Check(ApAaAsk(&a, true, true, false, 1000) == APAA_UP && a.held, "the setting on - up, held for AA");
    Check(ApAaAsk(&a, true, true, true, 2000) == APAA_UP && a.held, "asked again while held - up still");
    memset(&a, 0, sizeof(a));
    Check(ApAaAsk(&a, true, true, true, 1000) == APAA_NONE && !a.held, "up by hand already - left to the hand");
    Check(ApAaAsk(&a, false, true, true, 1000) == APAA_NONE && !a.offAt, "gone, not held - nothing to put down");
}

static void TestGone()
{
    ApAa a;
    memset(&a, 0, sizeof(a));
    ApAaAsk(&a, true, true, false, 1000);
    Check(ApAaAsk(&a, false, true, true, 5001) == APAA_NONE && a.held && a.offAt, "the phone gone - a minute yet");
    Check(ApAaTick(&a, true, 5001 + kApAaOffMs - 1) == APAA_NONE && a.held, "before the minute - still up");
    Check(ApAaTick(&a, true, 5001 + kApAaOffMs) == APAA_DOWN && !a.held && !a.offAt, "the minute over - down");
    Check(ApAaTick(&a, true, 5001 + kApAaOffMs + 1) == APAA_NONE, "down once");
    ApAaAsk(&a, true, true, false, 1000);
    ApAaAsk(&a, false, true, true, 2000);
    Check(ApAaAsk(&a, true, true, true, 3000) == APAA_UP && !a.offAt, "back within the minute - stays up");
    Check(ApAaTick(&a, true, 2000 + kApAaOffMs) == APAA_NONE && a.held, "and the minute forgotten");
    a.offAt = 0;
    ApAaAsk(&a, false, true, true, 0);
    Check(a.offAt != 0, "gone at tick 0 - the mark still set");
}

static void TestSettingOff()
{
    ApAa a;
    memset(&a, 0, sizeof(a));
    Check(ApAaTick(&a, false, 1000) == APAA_NONE, "nothing held - nothing to do");
    ApAaAsk(&a, true, true, false, 1000);
    Check(ApAaTick(&a, true, 1000 + 10 * kApAaOffMs) == APAA_NONE, "the phone there - up however long");
    Check(ApAaTick(&a, false, 2000) == APAA_DOWN && !a.held, "the setting switched off - down at once");
}

static void TestNow()
{
    ApAa a;
    memset(&a, 0, sizeof(a));
    ApAaNow(&a, 1000);
    Check(!a.offAt, "now, not held - nothing");
    ApAaAsk(&a, true, true, false, 100000);
    ApAaNow(&a, 200001);
    Check(ApAaTick(&a, true, 200002) == APAA_DOWN && !a.held, "the button off - down at the next tick, no minute");
}

static void TestPan()
{
    ApAaPanIn in = { false, true, true, false, 0 };
    Check(ApAaPan(in) == APAN_OFF, "the phone joining - the BT modem let go");
    in.panUp = false;
    Check(ApAaPan(in) == APAN_NONE, "off already - nothing");
    in.link = true;
    in.linkMs = kApAaPanMs - 1;
    Check(ApAaPan(in) == APAN_NONE, "the session just begun - not yet");
    in.linkMs = kApAaPanMs;
    Check(ApAaPan(in) == APAN_ON, "the session runs - the BT modem");
    in.known = false;
    Check(ApAaPan(in) == APAN_NONE, "never online here - not tried");
    in.known = true;
    in.missed = true;
    Check(ApAaPan(in) == APAN_NONE, "left unanswered - not again");
    in.missed = false;
    in.panUp = true;
    Check(ApAaPan(in) == APAN_NONE, "online - kept");
}

int main()
{
    TestAsk();
    TestGone();
    TestSettingOff();
    TestNow();
    TestPan();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
