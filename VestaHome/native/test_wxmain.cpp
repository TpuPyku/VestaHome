// test_wxmain.cpp - wxmain.h: the weather widget's two numbers, the main one by the setting (test_wxmain.bat).
#include <stdio.h>
#include "wxmain.h"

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
    WxNums n = WxMainSide(WXM_NET, true, -3, true, 5);
    Check(n.mainHave && n.mainT == 5 && n.mainSrc == WXM_NET, "internet main: the internet's number big");
    Check(n.sideHave && n.sideT == -3, "internet main: the car's beside it");
    n = WxMainSide(WXM_NET, true, -3, false, 0);
    Check(!n.mainHave, "internet main, no internet: the main stays empty (no swap)");
    Check(n.sideHave && n.sideT == -3, "internet main, no internet: the car's still beside it");
    n = WxMainSide(WXM_CAR, true, -3, true, 5);
    Check(n.mainHave && n.mainT == -3 && n.mainSrc == WXM_CAR, "car main: the car's number big");
    Check(n.sideHave && n.sideT == 5, "car main: the internet's beside it");
    n = WxMainSide(WXM_CAR, false, 0, true, 5);
    Check(!n.mainHave, "car main, no car sensor: the main stays empty (no swap)");
    Check(n.sideHave && n.sideT == 5, "car main, no car sensor: the internet's still beside it");
    n = WxMainSide(WXM_CAR, true, 7, false, 0);
    Check(n.mainHave && n.mainT == 7 && !n.sideHave, "car main, no internet: nothing beside it");
    n = WxMainSide(WXM_NET, false, 0, false, 0);
    Check(!n.mainHave && !n.sideHave, "nothing at all");
    int t = 99;
    Check(WxSaver(WXM_CAR, true, -2, true, 4, &t) == WXS_NUM && t == -2, "the saver: the main one (the car's)");
    Check(WxSaver(WXM_NET, true, -2, true, 4, &t) == WXS_NUM && t == 4, "the saver: the main one (the internet's)");
    Check(WxSaver(WXM_NET, true, -2, false, 0, &t) == WXS_DASH, "the saver, the main one missing: a dash, not the other");
    Check(WxSaver(WXM_CAR, false, 0, true, 4, &t) == WXS_DASH, "the saver, no car sensor: a dash, not the internet's");
    Check(WxSaver(WXM_CAR, false, 0, false, 0, &t) == WXS_NONE, "the saver: none at all - no weather line");
    Check(WxSaver(WXM_NET, false, 0, false, 0, &t) == WXS_NONE, "the saver: none at all (internet main) - no line");
    Check(!wcscmp(WxDeg(5).s, L"+5\x00B0") && !wcscmp(WxDeg(-3).s, L"-3\x00B0") && !wcscmp(WxDeg(0).s, L"0\x00B0"),
          "the degrees: a sign, zero without one");
    Check(WxMainKey(L"car") == WXM_CAR && WxMainKey(L"net") == WXM_NET && WxMainKey(L"") == WXM_NET &&
          WxMainKey(L"x") == WXM_NET, "the ini's weather.main: car / net (net by default)");
    Check(!wcscmp(WxMainName(WXM_CAR), L"car") && !wcscmp(WxMainName(WXM_NET), L"net"), "the ini's names back");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
