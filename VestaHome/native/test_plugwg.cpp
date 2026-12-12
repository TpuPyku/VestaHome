// test_plugwg.cpp - an add-on widget's fields and drawing numbers (plugwg.cpp) on the PC (test_plugwg.bat).
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <math.h>
#include "plugwg.h"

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

static PwScale Scale(float lo, float hi)
{
    PwScale s = { lo, hi, 0, 0, true, true, false, false };
    return s;
}

static void TestKind()
{
    Check(PwKindOf(L"gauge") == PW_GAUGE, "gauge: the arc");
    Check(PwKindOf(L"chart") == PW_CHART, "chart: the chart");
    Check(PwKindOf(L"text") == PW_TEXT && PwKindOf(L"") == PW_TEXT && PwKindOf(L"pie") == PW_TEXT,
          "text, nothing or unknown: text");
}

static void TestCells()
{
    int w = 9, h = 9;
    Check(PwCells(L"1x1", &w, &h) && w == 1 && h == 1, "1x1");
    Check(PwCells(L"2x2", &w, &h) && w == 2 && h == 2, "2x2");
    Check(PwCells(L"6X4", &w, &h) && w == 6 && h == 4, "the largest, a capital X");
    Check(PwCells(L"3x1", &w, &h) && w == 3 && h == 1, "a wide one");
    w = h = 9;
    Check(!PwCells(L"7x1", &w, &h) && !PwCells(L"1x5", &w, &h) && w == 9 && h == 9, "past the grid: refused, unchanged");
    Check(!PwCells(L"0x1", &w, &h) && !PwCells(L"1x0", &w, &h) && !PwCells(L"-1x2", &w, &h), "none or below: refused");
    Check(!PwCells(L"2", &w, &h) && !PwCells(L"x2", &w, &h) && !PwCells(L"2x", &w, &h) && !PwCells(L"", &w, &h),
          "half of it: refused");
    Check(!PwCells(L"10x1", &w, &h) && !PwCells(L"1x10", &w, &h) && !PwCells(L"7x1", &w, &h), "two digits: refused");
    Check(!PwCells(L"2x2x", &w, &h) && !PwCells(L"2x2 ", &w, &h) && w == 9, "something after it: refused");
}

static void TestNum()
{
    float v = 5;
    Check(PwNum(L"7.4", &v) && Near(v, 7.4f), "a decimal point");
    Check(PwNum(L"-40", &v) && Near(v, -40), "a minus");
    Check(PwNum(L"2566", &v) && Near(v, 2566), "a whole number");
    v = 5;
    Check(!PwNum(L"7,4", &v) && !PwNum(L"—", &v) && !PwNum(L"", &v) && !PwNum(L"12abc", &v) && Near(v, 5),
          "a comma, a dash, nothing, letters after: not a number, unchanged");
}

static void TestPoints()
{
    float p[kPwPoints];
    Check(PwPoints(L"7.1,7.3,7.4", p, kPwPoints) == 3 && Near(p[0], 7.1f) && Near(p[1], 7.3f) && Near(p[2], 7.4f),
          "three numbers in order");
    Check(PwPoints(L"", p, kPwPoints) == 0, "none");
    Check(PwPoints(L"1,x,3,,4", p, kPwPoints) == 3 && Near(p[0], 1) && Near(p[1], 3) && Near(p[2], 4),
          "a bad one and an empty one passed over");
    Check(PwPoints(L"1,2,3,4,5", p, 3) == 3 && Near(p[0], 3) && Near(p[1], 4) && Near(p[2], 5),
          "more than room: the newest kept");
    Check(PwPoints(L"x,1,2,3,4", p, 3) == 3 && Near(p[0], 2) && Near(p[2], 4), "a bad one not counted for the newest");
    Check(PwPoints(L"-1.5,2", p, kPwPoints) == 2 && Near(p[0], -1.5f), "a minus");
    Check(PwPoints(L"1 , 2", p, kPwPoints) == 2 && Near(p[1], 2), "spaces round the commas");
}

static void TestWarn()
{
    PwScale s = Scale(0, 7000);
    Check(!PwWarned(s, 6500), "no warning given: none");
    s.warn = 6000;
    s.hasWarn = true;
    Check(PwWarned(s, 6000) && PwWarned(s, 6500), "at warn and above: warned");
    Check(!PwWarned(s, 5999), "below warn: not");
    PwScale f = Scale(0, 50);
    f.warnLow = 7;
    f.hasWarnLow = true;
    Check(PwWarned(f, 7) && PwWarned(f, 3), "at warnlow and below: warned");
    Check(!PwWarned(f, 7.5f), "above warnlow: not");
}

static void TestShare()
{
    PwScale s = Scale(40, 130);
    Check(Near(PwGaugeShare(s, 85), 0.5f), "the middle: half");
    Check(Near(PwGaugeShare(s, 40), 0) && Near(PwGaugeShare(s, 130), 1), "the ends");
    Check(Near(PwGaugeShare(s, 0), 0) && Near(PwGaugeShare(s, 200), 1), "out of the scale: clamped");
    PwScale none = { 0, 0, 0, 0, false, false, false, false };
    Check(Near(PwGaugeShare(none, 25), 0.25f), "no min / max: 0..100");
    PwScale bad = Scale(10, 10);
    Check(Near(PwGaugeShare(bad, 10), 0), "max not above min: nothing lit");
}

static void TestMinMax()
{
    float p[4] = { 7.3f, 6.9f, 8.1f, 7.0f }, mn, mx;
    PwMinMax(p, 4, &mn, &mx);
    Check(Near(mn, 6.9f) && Near(mx, 8.1f), "the least and the most");
    PwMinMax(p, 1, &mn, &mx);
    Check(Near(mn, 7.3f) && Near(mx, 7.3f), "one number: both it");
}

static void TestRange()
{
    float p[3] = { 10, 20, 30 }, lo, hi;
    PwScale none = { 0, 0, 0, 0, false, false, false, false };
    PwRange(none, p, 3, &lo, &hi);
    Check(Near(lo, 8) && Near(hi, 32), "by the data, a tenth of room each side");
    PwRange(Scale(0, 100), p, 3, &lo, &hi);
    Check(Near(lo, 0) && Near(hi, 100), "min and max given: theirs");
    PwScale onlyLo = none;
    onlyLo.lo = 0;
    onlyLo.hasLo = true;
    PwRange(onlyLo, p, 3, &lo, &hi);
    Check(Near(lo, 0) && Near(hi, 32), "min given: the top by the data");
    float flat[2] = { 50, 50 };
    PwRange(none, flat, 2, &lo, &hi);
    Check(Near(lo, 45) && Near(hi, 55), "flat data: a tenth of the value round it");
    float zero[1] = { 0 };
    PwRange(none, zero, 1, &lo, &hi);
    Check(Near(lo, -1) && Near(hi, 1), "flat at zero: one round it");
    PwRange(none, p, 0, &lo, &hi);
    Check(Near(lo, -0.1f) && Near(hi, 1.1f), "no data: 0..1 with its room (the array not read)");
    float near[2] = { 1, 6 };
    PwRange(none, near, 2, &lo, &hi);
    Check(Near(lo, 0.5f) && Near(hi, 6.5f), "a small spread: a tenth of it, not of the value");
    PwScale onlyHi = none;
    onlyHi.hi = 5;
    onlyHi.hasHi = true;
    PwRange(onlyHi, p, 3, &lo, &hi);
    Check(Near(hi, 5) && Near(lo, 4), "max given under the data: one below it");
    PwScale same = Scale(3, 3);
    PwRange(same, p, 3, &lo, &hi);
    Check(Near(lo, 3) && Near(hi, 4), "min = max given: one above min");
}

static void TestY()
{
    Check(PwY(100, 0, 100, 50, 100) == 50, "the top of the scale: the top row");
    Check(PwY(0, 0, 100, 50, 100) == 150, "the bottom of the scale: the bottom row");
    Check(PwY(50, 0, 100, 50, 100) == 100, "the middle");
    Check(PwY(500, 0, 100, 50, 100) == 50 && PwY(-5, 0, 100, 50, 100) == 150, "out of the scale: clamped");
}

static void TestNumText()
{
    wchar_t s[16];
    PwNumText(7.4f, s, 16);
    Check(!wcscmp(s, L"7,4"), "one decimal with a comma");
    PwNumText(2566, s, 16);
    Check(!wcscmp(s, L"2566"), "a whole number: no decimals");
    PwNumText(-40, s, 16);
    Check(!wcscmp(s, L"-40"), "a minus");
    PwNumText(-0.5f, s, 16);
    Check(!wcscmp(s, L"-0,5"), "a minus under one");
    PwNumText(7.96f, s, 16);
    Check(!wcscmp(s, L"8"), "rounded to a whole one");
    PwNumText(-0.02f, s, 16);
    Check(!wcscmp(s, L"0"), "nearly zero: zero, no minus");
    PwNumText(11.85f, s, 16);
    Check(!wcscmp(s, L"11,9"), "rounded to one decimal");
    PwNumText(2566, s, 3);
    Check(!wcscmp(s, L"25"), "cut to its room");
    PwNumText(7.4f, s, 3);
    Check(!wcscmp(s, L"7,"), "a decimal cut to its room");
}

static void TestSpan()
{
    wchar_t s[24];
    PwSpanText(45, s, 24);
    Check(!wcscmp(s, L"45 с"), "seconds");
    PwSpanText(600, s, 24);
    Check(!wcscmp(s, L"10 мин"), "minutes");
    PwSpanText(3600, s, 24);
    Check(!wcscmp(s, L"1 ч"), "an hour");
    PwSpanText(5400, s, 24);
    Check(!wcscmp(s, L"1 ч 30 мин"), "an hour and a half");
    PwSpanText(90, s, 24);
    Check(!wcscmp(s, L"1 мин"), "a minute and a half: the minutes");
    PwSpanText(0, s, 24);
    Check(!s[0], "none: nothing");
    PwSpanText(1, s, 24);
    Check(!wcscmp(s, L"1 с"), "one second");
    PwSpanText(59, s, 24);
    Check(!wcscmp(s, L"59 с"), "the last of the seconds");
    PwSpanText(60, s, 24);
    Check(!wcscmp(s, L"1 мин"), "a minute");
    PwSpanText(5400, s, 4);
    Check(!wcscmp(s, L"1 ч"), "cut to its room");
}

int main()
{
    TestKind();
    TestCells();
    TestNum();
    TestPoints();
    TestWarn();
    TestShare();
    TestMinMax();
    TestRange();
    TestY();
    TestNumText();
    TestSpan();
    printf("test_plugwg: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
