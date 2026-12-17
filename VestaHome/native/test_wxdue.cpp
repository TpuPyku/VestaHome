// test_wxdue.cpp - when the weather is asked again (wxdue.cpp) on the PC (test_wxdue.bat).
#include <windows.h>
#include <stdio.h>
#include "wxdue.h"

static int s_failed, s_checks;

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
    Check(!WxDue(true, true, kWxEveryMs, 1000, false), "good: 30 min not past - not yet");
    Check(WxDue(true, true, kWxEveryMs + 1, 1000, false), "good: over 30 min - again");
    Check(!WxDue(true, false, 0, kWxRetryMs, false), "failed: 5 min not past - not yet");
    Check(WxDue(true, false, 0, kWxRetryMs + 1, false), "failed: over 5 min - again");
    Check(WxDue(false, true, 0, kWxRetryMs + 1, false), "no data: over 5 min - again");
    Check(WxDue(true, false, 0, 1000, true), "failed, the internet just came - at once");
    Check(WxDue(false, false, 0, 1000, true), "no data, the internet just came - at once");
    Check(!WxDue(true, true, 1000, 1000, true), "good and fresh, the internet came - not needed");
    Check(!WxDue(true, false, 0, kWxRetryMs + 1, false, true), "the unit's Wi-Fi a hotspot, no internet: not asked (vhcan21)");
    Check(!WxDue(false, false, 0, kWxRetryMs + 1, true, true), "a hotspot, no internet: not even when it came");
    Check(WxDue(true, false, 0, kWxRetryMs + 1, false, false), "no hotspot: as before");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
