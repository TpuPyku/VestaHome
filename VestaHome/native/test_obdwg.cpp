// test_obdwg.cpp - VestaHome's own OBD2 widgets (obdwg.cpp) on the PC (test_obdwg.bat).
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <math.h>
#include "obdwg.h"
#include "obdinfo.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static bool Near(float a, float b) { return fabs(a - b) < 0.001f; }

static ObdInfo None()   // an adapter that answered nothing
{
    ObdInfo o;
    memset(&o, 0, sizeof(o));
    o.rpm = o.speed = o.coolant = o.load = o.throttle = o.fuel = o.maf100 = o.mil = o.dtcs = -1;
    o.intake = o.ambient = -1000;   // (obdinfo.h: the temperatures' "none")
    return o;
}

static bool Is(const ObdInfo& o, int v, const wchar_t* text, bool num, float n)
{
    wchar_t s[24];
    float f = -999;
    bool alarm = true;
    bool has = ObdValue(o, v, s, 24, &f, &alarm);
    return !wcscmp(s, text) && has == num && (!num || Near(f, n)) && !alarm;
}

static void TestNone()
{
    ObdInfo o = None();
    for (int v = 0; v < OV_COUNT; v++)
        Check(Is(o, v, L"—", false, 0), "no answer: a dash, no number, no alarm");
}

static void TestValues()
{
    ObdInfo o = None();
    o.rpm = 2566;
    o.speed = 87;
    o.coolant = 92;
    o.load = 34;
    o.throttle = 0;
    o.intake = -12;
    o.ambient = 0;
    o.fuel = 100;
    o.maf100 = 745;
    wcscpy(o.volt, L"14.2V");
    Check(Is(o, OV_RPM, L"2566", true, 2566), "the revolutions");
    Check(Is(o, OV_SPEED, L"87", true, 87), "the speed");
    Check(Is(o, OV_COOL, L"92", true, 92), "the coolant");
    Check(Is(o, OV_LOAD, L"34", true, 34), "the load");
    Check(Is(o, OV_THROTTLE, L"0", true, 0), "the throttle shut: 0, a value");
    Check(Is(o, OV_INTAKE, L"-12", true, -12), "the intake below zero");
    Check(Is(o, OV_AMBIENT, L"0", true, 0), "zero outside: a value");
    o.intake = o.ambient = -1;
    Check(Is(o, OV_INTAKE, L"-1", true, -1) && Is(o, OV_AMBIENT, L"-1", true, -1), "a degree of frost: a value");
    Check(Is(o, OV_FUEL, L"100", true, 100), "the tank full");
    Check(Is(o, OV_MAF, L"7,5", true, 7.45f), "the air flow: g/s, one decimal, a comma");
    Check(Is(o, OV_VOLT, L"14,2", true, 14.2f), "the voltage: ATRV's \"14.2V\"");
    o.maf100 = 744;
    Check(Is(o, OV_MAF, L"7,4", true, 7.44f), "the air flow rounded down");
    o.maf100 = 0;
    Check(Is(o, OV_MAF, L"0", true, 0), "no air flow: 0");
    wcscpy(o.volt, L"12.6");
    Check(Is(o, OV_VOLT, L"12,6", true, 12.6f), "the voltage without its V");
    wcscpy(o.volt, L"12v");
    Check(Is(o, OV_VOLT, L"12", true, 12), "a small v, whole");
    wcscpy(o.volt, L"?");
    Check(Is(o, OV_VOLT, L"—", false, 0), "not a number: none");
    wcscpy(o.volt, L"12.6VV");
    Check(Is(o, OV_VOLT, L"—", false, 0), "something after the V: none");
    wcscpy(o.volt, L"V");
    Check(Is(o, OV_VOLT, L"—", false, 0), "the V alone: none");
}

static void TestMil()
{
    ObdInfo o = None();
    wchar_t s[24];
    float f = 5;
    bool alarm = true;
    o.mil = 0;
    o.dtcs = 0;
    Check(!ObdValue(o, OV_MIL, s, 24, &f, &alarm) && !wcscmp(s, L"нет") && !alarm, "the lamp off, no codes: «нет»");
    o.dtcs = 1;
    Check(!ObdValue(o, OV_MIL, s, 24, &f, &alarm) && !wcscmp(s, L"1") && !alarm, "a code kept, the lamp off: 1");
    o.dtcs = 2;
    Check(!ObdValue(o, OV_MIL, s, 24, &f, &alarm) && !wcscmp(s, L"2") && !alarm, "codes kept, the lamp off: their count");
    o.mil = 1;
    Check(!ObdValue(o, OV_MIL, s, 24, &f, &alarm) && !wcscmp(s, L"2") && alarm, "the lamp on: in alarm");
    o.dtcs = -1;
    Check(!ObdValue(o, OV_MIL, s, 24, &f, &alarm) && !wcscmp(s, L"горит") && alarm, "the lamp on, codes not told");
    ObdValue(o, OV_MIL, s, 3, &f, &alarm);
    Check(!wcscmp(s, L"го"), "the lamp's word cut to its room");
    o.mil = -1;
    o.dtcs = 3;
    Check(!ObdValue(o, OV_MIL, s, 24, &f, &alarm) && !wcscmp(s, L"—") && !alarm, "the lamp not told: a dash");
    o.rpm = 123456;
    ObdValue(o, OV_RPM, s, 4, &f, &alarm);
    Check(!wcscmp(s, L"123"), "cut to its room");
}

static bool Scale(int v, PwKind kind, float lo, float hi)
{
    const ObdLook& l = ObdLookOf(v);
    return l.kind == kind && l.sc.hasLo && l.sc.hasHi && Near(l.sc.lo, lo) && Near(l.sc.hi, hi);
}

static void TestLooks()   // as VestaTrip's (sensorwg.cpp), the user's ranges
{
    Check(Scale(OV_RPM, PW_GAUGE, 0, 7000) && ObdLookOf(OV_RPM).sc.hasWarn && Near(ObdLookOf(OV_RPM).sc.warn, 6000) &&
          !ObdLookOf(OV_RPM).sc.hasWarnLow, "the revolutions: 0-7000, warned from 6000");
    Check(Scale(OV_SPEED, PW_GAUGE, 0, 200) && !ObdLookOf(OV_SPEED).sc.hasWarn, "the speed: 0-200");
    Check(Scale(OV_COOL, PW_GAUGE, 40, 130) && Near(ObdLookOf(OV_COOL).sc.warn, 105), "the coolant: 40-130, 105");
    Check(Scale(OV_LOAD, PW_GAUGE, 0, 100) && Scale(OV_THROTTLE, PW_GAUGE, 0, 100) && Scale(OV_FUEL, PW_GAUGE, 0, 100),
          "the percents: 0-100");
    Check(Scale(OV_INTAKE, PW_GAUGE, -40, 130) && Scale(OV_AMBIENT, PW_GAUGE, -40, 130) &&
          !ObdLookOf(OV_INTAKE).sc.hasWarn, "the air's temperatures: -40..130");
    const PwScale& v = ObdLookOf(OV_VOLT).sc;
    Check(Scale(OV_VOLT, PW_GAUGE, 10, 16) && v.hasWarn && Near(v.warn, 15) && v.hasWarnLow && Near(v.warnLow, 11.8f),
          "the voltage: 10-16, over 15, under 11.8");
    Check(ObdLookOf(OV_MAF).kind == PW_CHART && ObdLookOf(OV_MAF).span == 600 && !ObdLookOf(OV_MAF).sc.hasLo,
          "the air flow: a chart of 10 minutes, its own scale");
    const PwScale& m = ObdLookOf(OV_MAF).sc;
    Check(!m.hasHi && !m.hasWarn && !m.hasWarnLow, "the air flow: no warning");
    const PwScale& l = ObdLookOf(OV_MIL).sc;
    Check(ObdLookOf(OV_MIL).kind == PW_TEXT && !l.hasLo && !l.hasHi && !l.hasWarn && !l.hasWarnLow,
          "the lamp: the 1x1 alone, no scale");
    for (int i = 0; i < OV_COUNT; i++)
        Check((ObdLookOf(i).span > 0) == (ObdLookOf(i).kind == PW_CHART), "a period: the charts' alone");
    Check(!wcscmp(ObdLookOf(OV_COOL).shortT, L"ОЖ") && !wcscmp(ObdLookOf(OV_COOL).unit, L"°C") &&
          !wcscmp(ObdLookOf(OV_RPM).id, L"rpm"), "a short caption, the unit, the id");
    for (int i = 0; i < OV_COUNT; i++)
        Check(wcslen(ObdLookOf(i).shortT) < 16 && wcslen(ObdLookOf(i).title) < 40 && wcslen(ObdLookOf(i).unit) < 24 &&
              ObdLookOf(i).id[0], "each fits PlugWidget's fields");
}

static void TestWidgets()
{
    Check(ObdWgCount() == 21, "11 values, 10 of them a 2x2 too");
    int v = -1, charts = 0;
    PwKind k = PW_CHART;
    ObdWgOf(0, &v, &k);
    Check(v == OV_RPM && k == PW_TEXT, "first: the revolutions' 1x1");
    ObdWgOf(1, &v, &k);
    Check(v == OV_RPM && k == PW_GAUGE, "then their gauge");
    ObdWgOf(20, &v, &k);
    Check(v == OV_MIL && k == PW_TEXT, "last: the lamp's 1x1");
    ObdWgOf(17, &v, &k);
    Check(v == OV_MAF && k == PW_CHART, "the air flow's chart");
    for (int i = 0; i < ObdWgCount(); i++) {
        ObdWgOf(i, &v, &k);
        charts += k == PW_CHART;
    }
    Check(charts == kObdCharts && ObdWgCount() <= kObdWgMax, "the charts' room, the widgets' room");
    wchar_t s[40];
    ObdWgKey(0, s, 40);
    Check(!wcscmp(s, L"obd.s.rpm"), "the 1x1's key");
    ObdWgKey(1, s, 40);
    Check(!wcscmp(s, L"obd.g.rpm"), "the gauge's key");
    ObdWgKey(17, s, 40);
    Check(!wcscmp(s, L"obd.c.maf"), "the chart's key");
    ObdWgKey(20, s, 40);
    Check(!wcscmp(s, L"obd.s.mil"), "the lamp's key");
    ObdWgKey(0, s, 5);
    Check(!wcscmp(s, L"obd."), "a key cut to its room");
    for (int i = 0; i < ObdWgCount(); i++)
        for (int j = 0; j < i; j++) {
            wchar_t a[40];
            ObdWgKey(i, s, 40);
            ObdWgKey(j, a, 40);
            Check(wcscmp(s, a) != 0, "the keys differ");
        }
}

static void TestHist()
{
    ObdHist h;
    memset(&h, 0, sizeof(h));
    for (int i = 0; i < 9; i++)
        ObdHistTick(&h, 600, true, 1);
    Check(h.n == 0, "600 s: nothing for 9 seconds");
    ObdHistTick(&h, 600, true, 7);
    Check(h.n == 1 && Near(h.pts[0], 7), "the tenth second: a point, the value then");
    for (int i = 0; i < 10; i++)
        ObdHistTick(&h, 600, false, 9);
    Check(h.n == 1, "no value: no point");
    for (int i = 0; i < 10; i++)
        ObdHistTick(&h, 600, true, 8);
    Check(h.n == 2 && Near(h.pts[1], 8), "the value again: the next point");
    memset(&h, 0, sizeof(h));
    for (int i = 0; i < kPwPoints + 5; i++)
        ObdHistTick(&h, 30, true, (float)i);
    bool all = true;
    for (int i = 0; i < kPwPoints; i++)
        all = all && Near(h.pts[i], (float)(i + 5));
    Check(h.n == kPwPoints && all, "a short period: each second, the oldest gone when full");
    memset(&h, 0, sizeof(h));
    ObdHistTick(&h, 0, true, 3);
    Check(h.n == 1, "no period: each second");
    memset(&h, 0, sizeof(h));
    ObdHistTick(&h, 119, true, 3);
    Check(h.n == 1, "under 2 minutes: each second");
    ObdHistTick(&h, 120, true, 3);
    Check(h.n == 1, "2 minutes: every 2 seconds");
    ObdHistTick(&h, 120, true, 3);
    Check(h.n == 2, "... the second one");
}

int main()
{
    TestNone();
    TestValues();
    TestMil();
    TestLooks();
    TestWidgets();
    TestHist();
    printf("test_obdwg: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
