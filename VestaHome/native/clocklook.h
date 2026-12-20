// clocklook.h - the clock widget's layout (the user 2026-12-20: a clock widget of any size): in a w x h box the
// biggest "12:34" that fits its width and height, the date under it when the box is tall enough, the two centred in
// the height. Pixel sizes for VestaHome's T() (Tahoma bold: the digits' width and cap height as % of the size).
// Tested by test_clocklook.
#pragma once

enum { kClockPad = 12,       // the margin at each side
       kClockDigitsW = 290,  // "00:00" in Tahoma bold: 2.9 x its size wide
       kClockCap = 73,       // the digits' height: 73 % of the size
       kClockDateMin = 12, kClockDateMax = 30, kClockDateFrom = 100,   // the date: its sizes, from this box height
       kClockGap = 10,       // between the time and the date, at its least
       kClockShortW = 200 }; // narrower: the date without the weekday

struct ClockLook { int timeSize, timeY;   // the digits' size and baseline (from the box's top)
                   bool date, dateShort; int dateSize, dateY; };

static inline int ClockClamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static inline void ClockLookOf(int w, int h, ClockLook* c)
{
    c->date = h >= kClockDateFrom;
    c->dateShort = w < kClockShortW;
    c->dateSize = c->date ? ClockClamp(h * 12 / 100, kClockDateMin, kClockDateMax) : 0;
    int gap = c->date ? kClockGap + c->dateSize / 3 : 0, dateH = c->date ? c->dateSize + gap : 0;
    int byH = (h - 2 * kClockPad - dateH) * 100 / kClockCap, byW = (w - 2 * kClockPad) * 100 / kClockDigitsW;
    c->timeSize = ClockClamp(byH < byW ? byH : byW, 10, 1000);
    int cap = c->timeSize * kClockCap / 100, top = (h - cap - dateH) / 2;
    c->timeY = (top > 0 ? top : 0) + cap;
    c->dateY = c->date ? c->timeY + gap + c->dateSize * 80 / 100 : 0;
}
