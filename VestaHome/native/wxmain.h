// wxmain.h - the weather widget's two numbers (the user 2026-12-11): the internet's weather and the car's outside
// sensor ("за бортом", CAN / the MCU's climate), both shown; which one is the big one is a setting ("Главная цифра",
// VestaHome.ini weather.main=net|car) - no swap by itself any more (was: no internet - the car's number took the
// main place). The saver shows the main one too (the user 2026-12-11: "на заставке погода по главной цифре"), a
// dash while it has none. Plain functions, tested by test_wxmain.
#ifndef WXMAIN_H
#define WXMAIN_H

#include <wchar.h>

enum { WXM_NET, WXM_CAR };   // the main number's source

struct WxNums {
    int mainSrc;                // WXM_*: the main's source (the side's is the other)
    bool mainHave, sideHave;    // has it a number (false: the main shows a dash, the side nothing)
    int mainT, sideT;           // degrees
};

static WxNums WxMainSide(int pref, bool haveCar, int car, bool haveNet, int net)
{
    WxNums n;
    bool carMain = pref == WXM_CAR;
    n.mainSrc = carMain ? WXM_CAR : WXM_NET;
    n.mainHave = carMain ? haveCar : haveNet;
    n.mainT = carMain ? car : net;
    n.sideHave = carMain ? haveNet : haveCar;
    n.sideT = carMain ? net : car;
    return n;
}

struct WxDegText { wchar_t s[12]; };

static WxDegText WxDeg(int t)   // "+5°", "-3°"; zero without a sign (the user 2026-12-30)
{
    WxDegText d;
    _snwprintf(d.s, 12, t ? L"%+d°" : L"%d°", t);
    d.s[11] = 0;
    return d;
}

enum { WXS_NONE, WXS_DASH, WXS_NUM };   // the saver's weather: no line, a dash, the number

// The saver's number: the main one (*t), a dash while only the other has one, no line when neither has.
static int WxSaver(int pref, bool haveCar, int car, bool haveNet, int net, int* t)
{
    WxNums n = WxMainSide(pref, haveCar, car, haveNet, net);
    if (n.mainHave)
        *t = n.mainT;
    return n.mainHave ? WXS_NUM : n.sideHave ? WXS_DASH : WXS_NONE;
}

static int WxMainKey(const wchar_t* v)   // the ini's value: "car", anything else the internet's (the default)
{
    return !wcscmp(v, L"car") ? WXM_CAR : WXM_NET;
}

static const wchar_t* WxMainName(int src)
{
    return src == WXM_CAR ? L"car" : L"net";
}

#endif
