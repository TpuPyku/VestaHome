// test_logflag.cpp - logflag.h: the logs' switch looked at again early in a run (test_logflag.bat).
#include <stdio.h>
#include "logflag.h"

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
    Check(!LogFlagAgain(true, 6000, 0), "on: never looked at again");
    Check(LogFlagAgain(false, kLogFlagEveryMs, 0), "off: looked at again once kLogFlagEveryMs passed");
    Check(!LogFlagAgain(false, kLogFlagEveryMs - 1, 0), "off: not before");
    Check(LogFlagAgain(false, 30000, 30000 - kLogFlagEveryMs) && !LogFlagAgain(false, 30000, 30001 - kLogFlagEveryMs),
          "off: every kLogFlagEveryMs from the last look");
    Check(LogFlagAgain(false, kLogFlagForMs - 1, 0), "off: till kLogFlagForMs");
    Check(!LogFlagAgain(false, kLogFlagForMs, 0), "off: no more after kLogFlagForMs (switched off: stays off)");
    printf("test_logflag: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
