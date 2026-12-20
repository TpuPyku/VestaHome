// test_clocklook.cpp - clocklook.h: the clock widget's layout in any size of its grid box (test_clocklook.bat).
#include <stdio.h>
#include "clocklook.h"

static int s_failed, s_checks;
static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

// The digits' estimated width fits w (the margins kept) and their cap height fits h.
static bool Fits(int w, int h, const ClockLook& c)
{
    bool time = c.timeSize * kClockDigitsW / 100 <= w - 2 * kClockPad && c.timeY - c.timeSize * kClockCap / 100 >= 0;
    bool date = !c.date || (c.dateY <= h - kClockPad / 2 && c.dateY > c.timeY);
    return time && date && c.timeY <= h;
}

int main()
{
    ClockLook a, b;
    ClockLookOf(120, 80, &a);   // one cell
    Check(!a.date, "one cell: the time alone");
    Check(Fits(120, 80, a) && a.timeSize >= 30, "one cell: big digits that fit");
    ClockLookOf(250, 170, &b);  // 2 x 2
    Check(b.date && Fits(250, 170, b), "2 x 2: the time and the date, both inside");
    Check(b.timeSize > a.timeSize, "bigger box - bigger digits");
    Check(!b.dateShort, "2 x 2: the full date");
    ClockLookOf(780, 400, &a);  // the whole page
    Check(a.date && Fits(780, 400, a) && a.timeSize >= 150, "whole page: huge digits");
    Check(a.dateSize <= kClockDateMax && a.dateSize >= kClockDateMin, "the date's size in its bounds");
    ClockLookOf(780, 80, &a);   // a wide strip one row tall
    Check(!a.date && Fits(780, 80, a), "a strip: the time by the height");
    ClockLookOf(120, 400, &b);  // a tall narrow column
    Check(Fits(120, 400, b), "a column: by the width");
    Check(b.date && b.dateShort, "a column: the date without the weekday");
    Check(b.timeSize * kClockDigitsW / 100 > 120 - 2 * kClockPad - 10, "a column: as wide as it can");
    int mid = 400 / 2, top = b.timeY - b.timeSize * kClockCap / 100, bottom = b.date ? b.dateY : b.timeY;
    Check(top + bottom >= 2 * mid - 30 && top + bottom <= 2 * mid + 30, "a column: centred in the height");
    ClockLookOf(10, 10, &a);    // smaller than anything real: no nonsense
    Check(a.timeSize >= 10 && !a.date, "tiny: the least size, no date");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
