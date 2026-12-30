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

static void TestChord()
{
    Check(PwChord(10, 0) == 20, "through the centre: the diameter");
    Check(PwChord(10, 6) == 16 && PwChord(10, -6) == 16, "6 off: 2 x 8, either side");
    Check(PwChord(10, 10) == 0 && PwChord(10, 11) == 0, "at the edge and past it: none");
    Check(PwChord(10, 9) == 8, "near the edge: rounded down (2 x 4.35)");
    Check(PwChord(1, 0) == 2, "the smallest: 2 x 1");
}

// A bold digit about 0.6 of the size wide, as the head unit's font
static int FakeWidth(void*, const wchar_t* s, int size)
{
    return (int)wcslen(s) * size * 6 / 10;
}

static int Wide(void*, const wchar_t*, int) { return 10000; }
static int Fixed(void* ctx, const wchar_t*, int) { return *(int*)ctx; }   // any size: that wide
static int Upto(void* ctx, const wchar_t*, int size) { return size <= *(int*)ctx ? 0 : 10000; }   // fits up to

// The number and the unit inside the band, kPwGap clear of its inner edge: checked against the chord at their top and
// bottom; the unit kPwGap over min / max (their cap 8 over ly)
static bool Inside(const PwGauge& g, const wchar_t* v)
{
    int ri = g.rt - (g.bw + 1) / 2 - kPwGap, cap = g.big * 72 / 100;
    int vw = FakeWidth(0, v, g.big), top = g.base - cap - g.cy, bot = g.base - g.cy;
    return vw <= PwChord(ri, top) && vw <= PwChord(ri, bot) && g.ubase + 3 - g.cy < ri &&
           g.ubase + 3 + kPwGap <= g.ly - 8;
}

// The band: 12 px at r 100 (as VestaTrip's), 6 at least; the tip's disc 3/4 of it, inside r; min / max right of the
// band's inner end (its corner 0.866 of the inner edge from cx), 4 px clear
static bool Band(const PwGauge& g)
{
    int bw = g.r * 12 / 100 + (g.r * 12 % 100 >= 50);
    return g.bw == (bw < 6 ? 6 : bw) && g.tip == g.bw * 3 / 4 && g.rt == g.r - g.tip &&
           g.ex <= (g.rt - g.bw / 2) * 866 / 1000 - 4 && g.ex > (g.rt - g.bw / 2) * 866 / 1000 - 6;
}

static void TestImageTap()
{
    int x, y;
    PwBox b;
    Check(PwBtnBox(250, 77, &b) && b.l == 158 && b.r == 242 && b.t == 8 && b.b == 69, "the button, a row: its whole height");
    Check(PwBtnBox(250, 160, &b) && b.l == 154 && b.r == 238 && b.t == 104 && b.b == 148, "bigger: at the bottom");
    Check(!PwBtnBox(121, 77, &b) && PwBtnBox(184, 77, &b) && !PwBtnTap(100, 40, 121, 77), "one cell: none");
    Check(PwBtnTap(150, 0, 250, 77) && PwBtnTap(249, 76, 250, 77) && !PwBtnTap(149, 40, 250, 77) &&
          !PwBtnTap(250, 40, 250, 77) && !PwBtnTap(200, -1, 250, 77) && !PwBtnTap(200, 77, 250, 77), "its taps, a row");
    Check(PwBtnTap(146, 96, 250, 160) && !PwBtnTap(200, 95, 250, 160) && PwBtnTap(200, 159, 250, 160), "its taps, bigger");
    Check(!PwBtnTap(-1000, -1000, 250, 77), "no tap (a list's): no");
    Check(PwImageTap(8, 44, 500, 120, &x, &y) && x == 0 && y == 0, "the picture's corner: 0, 0");
    Check(PwImageTap(507, 163, 500, 120, &x, &y) && x == 499 && y == 119, "its last pixel");
    Check(!PwImageTap(508, 100, 500, 120, &x, &y) && !PwImageTap(100, 164, 500, 120, &x, &y), "right of it, under it: no");
    Check(!PwImageTap(7, 100, 500, 120, &x, &y) && !PwImageTap(100, 30, 500, 120, &x, &y), "left of it, the caption: no");
    Check(!PwImageTap(-1000, -1000, 500, 120, &x, &y), "no tap (a list's): no");
    PwImageSize(453, 198, &x, &y);
    Check(x == 437 && y == 146, "the picture's size: the widget's, less its caption and edges");
    PwImageSize(32, 68, &x, &y);
    Check(x == 16 && y == 16, "the smallest exactly");
    PwImageSize(10, 10, &x, &y);
    Check(x == 16 && y == 16, "no room: the smallest");
}

static void TestGauge()
{
    static const int kSize[4][2] = { { 250, 163 }, { 250, 248 }, { 376, 163 }, { 502, 334 } };   // 2x2 2x3 3x2 4x4
    static const wchar_t* kVal[5] = { L"7 000", L"-40", L"14,2", L"3 461", L"5" };
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 5; k++) {
            int w = kSize[i][0], h = kSize[i][1];
            PwGauge g;
            PwGaugeLayout(100, 50, w, h, kVal[k], true, FakeWidth, 0, &g);
            Check(Inside(g, kVal[k]), "the number and its unit inside the band");
            Check(Band(g), "the band's width, the tip, min / max beside its ends");
            Check(g.cy - g.r - 1 >= 50 + kPwCaption, "the arc under the caption");
            Check(g.cy + g.rt / 2 + g.tip <= 50 + h - 8, "the tip at the arc's ends on the card");
            Check(g.ly <= 50 + h - 8 && g.cx - g.r >= 108, "the arc and min / max (their baseline) on the card");
            Check(g.cx == 100 + w / 2, "the arc in the middle");
        }
    PwGauge g;
    PwGaugeLayout(0, 0, 250, 163, L"7 000", true, FakeWidth, 0, &g);
    Check(g.r == 75 && g.bw == 9 && g.rt == 69, "2x2: the radius down from the width's till the tip fits under it");
    Check(g.cy == 38 + (117 - (76 + 34 + 6)) / 2 + 76, "2x2: the arc in the middle of the field");
    Check(g.ex == 52 && g.ly == g.cy + 34 + 4, "2x2: min / max beside the band's ends");
    Check(g.big == 36, "\"7 000\": as big as fits the chord");
    Check(g.uw == PwChord(58, g.base - g.cy + 18), "the unit's room: the chord at its bottom");
    PwGaugeLayout(0, 0, 250, 163, L"5", true, FakeWidth, 0, &g);
    Check(g.big == 43, "\"5\": bigger, down to min / max");
    Check(g.base - 30 == g.cy - (30 + 18) / 2 && g.ubase == g.base + 15, "the block (number + unit) centred");
    PwGaugeLayout(0, 0, 250, 300, L"5", false, FakeWidth, 0, &g);
    Check(g.r == 116 && g.bw == 14 && g.tip == 10, "2x3: the radius by the width, a wider band");
    Check(g.big == 64 && g.uw == 0, "the size's top; no unit: no room for it");
    Check(g.base == g.cy + 23, "no unit: the number alone in the middle");
    int c = 104;
    PwGaugeLayout(0, 0, 250, 163, L"x", true, Fixed, &c, &g);
    Check(g.big == 43, "as wide as the chord at its top: fits");
    c = 105;
    PwGaugeLayout(0, 0, 250, 163, L"x", true, Fixed, &c, &g);
    Check(g.big == 41, "a pixel wider: smaller, to a wider chord");
    c = 46;
    PwGaugeLayout(0, 0, 250, 300, L"x", true, Upto, &c, &g);
    Check(g.big == 46 && g.base == g.cy + 8, "46 with the unit: cap 33, the block 51 from 25 over cy");
    PwGaugeLayout(0, 0, 250, 300, L"x", false, Upto, &c, &g);
    Check(g.base == g.cy + 17, "46 alone: the block 33 from 16 over cy");
    PwGaugeLayout(0, 0, 250, 163, L"5", false, FakeWidth, 0, &g);
    Check(g.big == 50, "2x2, no unit: from two thirds of r");
    PwGaugeLayout(0, 0, 250, 301, L"5", false, FakeWidth, 0, &g);
    Check(g.cy == 38 + (255 - (117 + 53 + 10)) / 2 + 117, "2x3: the arc in the middle of the taller field");
    PwGaugeLayout(0, 0, 250, 105, L"5", false, FakeWidth, 0, &g);
    Check(g.r == 37 && g.bw == 6 && g.ex == 21, "r 37: the band's least, the ends 30 x 0.866 - 4 aside");
    PwGaugeLayout(0, 0, 250, 161, L"5", false, FakeWidth, 0, &g);
    Check(g.r == 74 && g.ex == 51, "r 74: (68 - 4) x 0.866 - 4");
    PwGaugeLayout(0, 0, 250, 163, L"x", true, Wide, 0, &g);
    Check(g.big == 12 && g.base == g.cy - 13 + 8, "never fits: the smallest, laid out");
    PwRing(60, &g);
    Check(g.r == 60 && g.bw == 7 && g.tip == 5 && g.rt == 55, "«Скорость»'s r 60: a band of 7 (7.2) round 55");
    PwRing(54, &g);
    Check(g.bw == 6 && g.rt == 50, "r 54: 6.48 - the band 6, round 50");
    PwRing(46, &g);
    Check(g.bw == 6 && g.tip == 4, "r 46: 5.52 - the least, 6");
    PwRing(63, &g);
    Check(g.bw == 8, "r 63: 7.56 - rounded up");
    PwGaugeLayout(0, 0, 250, 66, L"5", false, FakeWidth, 0, &g);
    Check(g.r == 12, "a card too low: the arc not below r 12");
    PwGaugeLayout(0, 0, 250, 162, L"5", false, FakeWidth, 0, &g);
    Check(g.r == 75, "75 + 1 + 34 + 6 = 116: just fits a field of 116");
    PwGaugeLayout(0, 0, 250, 300, L"5", false, FakeWidth, 0, &g);
    Check(g.cy == 38 + (254 - (117 + 53 + 10)) / 2 + 117, "2x3, a field of 254: the arc in its middle");
    PwGaugeLayout(0, 0, 138, 300, L"5", false, FakeWidth, 0, &g);
    Check(g.r == 60 && g.ex == 41, "r 60: min / max (55 - 3) x 0.866 - 4 aside");
    c = 180;
    PwGaugeLayout(0, 0, 250, 300, L"x", false, Fixed, &c, &g);
    Check(g.big == 64, "a band of 14: its inner edge 7 inside rt, the number as wide as the chord there");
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
    TestChord();
    TestGauge();
    TestImageTap();
    printf("test_plugwg: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
