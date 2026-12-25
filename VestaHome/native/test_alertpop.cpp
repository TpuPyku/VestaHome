// test_alertpop.cpp - the warnings' window: its queue, its time, the same thing twice (alertpop.h; test_alertpop.bat).
#include <stdio.h>
#include "alertpop.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static AlertMsg Msg(const wchar_t* title, const wchar_t* kind, int plug)
{
    AlertMsg a;
    memset(&a, 0, sizeof(a));
    wcscpy(a.title, title);
    wcscpy(a.kind, kind);
    a.plug = plug;
    return a;
}

static void Time()
{
    AlertPop p;
    AlertInit(&p);
    Check(!AlertStep(&p, false, 1000) && !p.shown, "nothing: no window");
    AlertClose(&p);
    Check(!p.n, "nothing to close");
    AlertMsg a = Msg(L"a", L"", 0), b = Msg(L"b", L"", 0);
    Check(AlertPush(&p, &a, 1000) == AP_ADDED && AlertPush(&p, &b, 1000) == AP_ADDED, "two of no kind: both");
    Check(AlertStep(&p, false, 1100) && p.shown && p.at == 1100 && p.m[0].title[0] == L'a', "the first shown");
    Check(AlertStep(&p, false, 1100 + kAlertMs - 1) && p.m[0].title[0] == L'a', "till its time");
    Check(AlertStep(&p, false, 1100 + kAlertMs) && p.m[0].title[0] == L'b' && p.at == 1100 + kAlertMs, "then the next");
    AlertClose(&p);
    Check(!AlertStep(&p, false, 20000) && !p.n, "a tap: closed, none left");
}

static void Blocked()
{
    AlertPop p;
    AlertInit(&p);
    AlertMsg a = Msg(L"a", L"", 0);
    AlertPush(&p, &a, 1000);
    Check(!AlertStep(&p, true, 1000) && p.n == 1, "the camera: it waits");
    Check(AlertStep(&p, false, 90000) && p.at == 90000, "... shown after it, its whole time");
    Check(!AlertStep(&p, true, 95000) && AlertStep(&p, false, 200000) && p.at == 200000, "the camera over it: again after");
}

static void Same()
{
    AlertPop p;
    AlertInit(&p);
    AlertMsg own = Msg(L"own", L"dtc", -1), vt = Msg(L"vt", L"dtc", 2), other = Msg(L"x", L"volt", 2);
    Check(AlertPush(&p, &own, 1000) == AP_ADDED && AlertPush(&p, &vt, 2000) == AP_CHANGED && p.n == 1 &&
          p.m[0].title[0] == L'v', "ours, then the add-on's: one window, its words");
    Check(AlertPush(&p, &own, 3000) == AP_DROPPED && p.m[0].title[0] == L'v', "ours after it: dropped");
    Check(AlertPush(&p, &other, 3000) == AP_ADDED && p.n == 2, "another kind: waits");
    AlertInit(&p);
    AlertPush(&p, &vt, 1000);
    AlertClose(&p);
    Check(AlertPush(&p, &own, 1000 + kAlertSameMs - 1) == AP_DROPPED, "closed: ours still dropped for a minute");
    Check(AlertPush(&p, &own, 1000 + kAlertSameMs) == AP_ADDED, "... then taken");
    AlertClose(&p);
    Check(AlertPush(&p, &vt, 1000 + kAlertSameMs + 5) == AP_ADDED, "the add-on's: a new code - always");
}

static void Full()
{
    AlertPop p;
    AlertInit(&p);
    AlertMsg a = Msg(L"a", L"", 0);
    for (int i = 0; i < kAlertQ; i++)
        AlertPush(&p, &a, 1);
    Check(p.n == kAlertQ && AlertPush(&p, &a, 1) == AP_DROPPED && p.n == kAlertQ, "full: dropped");
    Check(AlertGlass(&p, 5000) && !AlertGlass(&p, 5000 + kAlertGlassMs - 1) && AlertGlass(&p, 5000 + kAlertGlassMs),
          "the glass: not over itself");
}

int main()
{
    Time();
    Blocked();
    Same();
    Full();
    printf("test_alertpop: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
