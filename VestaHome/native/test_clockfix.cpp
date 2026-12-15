// clockfix.h: the MCU's clock taken whole or by its time of day only; the date from an HTTP answer's Date header.
#include "clockfix.h"
#include <stdio.h>
#include <string.h>

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static bool Is(const SYSTEMTIME& t, int y, int mo, int d, int h, int mi, int s)
{
    return t.wYear == y && t.wMonth == mo && t.wDay == d && t.wHour == h && t.wMinute == mi && t.wSecond == s;
}

static void TestMcu()
{
    SYSTEMTIME t;
    const unsigned char good[7] = { 0, 18, 40, 38, 26, 10, 24 };
    memset(&t, 0, sizeof(t));
    Check(McuClock(good, 2005, &t) == MCLK_FULL && Is(t, 2026, 10, 24, 18, 40, 38), "a real date - all of it");
    // HU 2026-11-20 (VestaLogs 3): 02.01.2005 11:43:37 - the time of day taken, the date not
    const unsigned char lost[7] = { 0, 0x0B, 0x2B, 0x25, 5, 1, 2 };
    memset(&t, 0, sizeof(t));
    Check(McuClock(lost, 2005, &t) == MCLK_TIME && t.wHour == 11 && t.wMinute == 43 && t.wSecond == 37,
          "the date lost, the system's not set either - the time of day");
    Check(McuClock(lost, 2026, &t) == MCLK_NONE, "the system's date is a real one (GPS, net) - the MCU's not taken");
    Check(McuClock(good, 2026, &t) == MCLK_FULL, "a real date is taken even then");
    const unsigned char badTime[7] = { 0, 24, 0, 0, 26, 10, 24 };
    Check(McuClock(badTime, 2005, &t) == MCLK_NONE, "hour 24 - nothing");
    const unsigned char badMin[7] = { 0, 1, 60, 0, 5, 1, 2 };
    Check(McuClock(badMin, 2005, &t) == MCLK_NONE, "minute 60 - nothing");
    const unsigned char badSec[7] = { 0, 1, 2, 60, 5, 1, 2 };
    Check(McuClock(badSec, 2005, &t) == MCLK_NONE, "second 60 - nothing");
    const unsigned char badMon[7] = { 0, 1, 2, 3, 26, 13, 2 };
    Check(McuClock(badMon, 2005, &t) == MCLK_TIME, "month 13 - the time of day only");
    const unsigned char badDay[7] = { 0, 1, 2, 3, 26, 1, 0 };
    Check(McuClock(badDay, 2005, &t) == MCLK_TIME, "day 0 - the time of day only");
    const unsigned char day32[7] = { 0, 1, 2, 3, 26, 1, 32 };
    Check(McuClock(day32, 2005, &t) == MCLK_TIME, "day 32 - the time of day only");
    const unsigned char y19[7] = { 0, 1, 2, 3, 19, 1, 2 };
    Check(McuClock(y19, 2019, &t) == MCLK_TIME, "year 2019 - not a real one");
    const unsigned char y20[7] = { 0, 23, 59, 59, 20, 12, 31 };
    Check(McuClock(y20, 2005, &t) == MCLK_FULL && Is(t, 2020, 12, 31, 23, 59, 59), "2020 and the edges - all");
    const unsigned char m1[7] = { 0, 0, 0, 0, 20, 1, 1 };
    Check(McuClock(m1, 2005, &t) == MCLK_FULL && Is(t, 2020, 1, 1, 0, 0, 0), "01.01.2020 00:00:00 - all");
    Check(McuClock(lost, 2020, &t) == MCLK_NONE, "the system at 2020 is a real one");
    Check(McuClock(lost, 2019, &t) == MCLK_TIME, "the system at 2019 is not");
    const unsigned char mon0[7] = { 0, 1, 2, 3, 26, 0, 2 };
    Check(McuClock(mon0, 2005, &t) == MCLK_TIME, "month 0 - the time of day only");
    t.wMilliseconds = 500;
    McuClock(lost, 2005, &t);
    Check(t.wMilliseconds == 0, "the time of day: milliseconds 0");
}

static void TestHttp()
{
    SYSTEMTIME t;
    memset(&t, 0, sizeof(t));
    Check(HttpDate("Fri, 20 Nov 2026 10:54:07 GMT", &t) && Is(t, 2026, 11, 20, 10, 54, 7), "RFC 1123");
    Check(HttpDate("  Sun, 06 Nov 1994 08:49:37 GMT", &t) && Is(t, 1994, 11, 6, 8, 49, 37), "spaces before it");
    static const char* mon[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    for (int i = 0; i < 12; i++) {
        char s[40];
        _snprintf(s, sizeof(s), "Mon, 01 %s 2027 00:00:00 GMT", mon[i]);
        Check(HttpDate(s, &t) && t.wMonth == i + 1, mon[i]);
    }
    Check(!HttpDate("", &t), "empty - no");
    Check(!HttpDate("Fri, 20 Foo 2026 10:54:07 GMT", &t), "an unknown month - no");
    Check(!HttpDate("Fri, 20 Nov 2026 10:54 GMT", &t), "no seconds - no");
    Check(!HttpDate("Fri, 32 Nov 2026 10:54:07 GMT", &t), "day 32 - no");
    Check(!HttpDate("Fri, 00 Nov 2026 10:54:07 GMT", &t), "day 0 - no");
    Check(!HttpDate("Fri, 20 Nov 2026 24:00:00 GMT", &t), "hour 24 - no");
    Check(!HttpDate("Fri, 20 Nov 2026 10:60:00 GMT", &t), "minute 60 - no");
    Check(!HttpDate("Fri, 20 Nov 2026 10:00:61 GMT", &t), "second 61 - no");
    Check(!HttpDate("Fri, 20 Nov 2026 10:00:00 MSK", &t), "not GMT - no");
    Check(HttpDate("Fri, 20 Nov 2026 23:59:60 GMT", &t) && t.wSecond == 59, "a leap second - 59");
    Check(!HttpDate("Fri, 20 Nov 2026 -1:00:00 GMT", &t), "hour -1 - no");
    Check(HttpDate("Sat, 31 Oct 2026 10:00:00 GMT", &t) && t.wDay == 31, "day 31");
    Check(!HttpDate("Fri, 20 anF 2026 10:00:00 GMT", &t), "a month's name across two - no");
    t.wMilliseconds = 7;
    t.wDayOfWeek = 9;
    Check(HttpDate("Fri, 20 Nov 2026 10:00:00 GMT", &t) && t.wMilliseconds == 0 && t.wDayOfWeek == 0, "the rest 0");
}

// GPS time t (s) seen at tick k, the clock off by d (s): what the check says
static int Step(GpsClock* c, __int64 t, DWORD k, __int64 d)
{
    return GpsClockStep(c, t, k, d);
}

static void TestGpsSteady()
{
    GpsClock c;
    memset(&c, 0, sizeof(c));
    Check(Step(&c, 1000, 5000, 100) == GCLK_WAIT, "the first fix - nothing yet");
    Check(Step(&c, 1000, 5000, 100) == GCLK_WAIT, "the same fix again - nothing");
    Check(Step(&c, 1002, 7000, 100) == GCLK_WAIT, "2 s later - too soon to tell it runs");
    Check(Step(&c, 1003, 8000, 100) == GCLK_SET, "3 s later, ran as the ticks - set");
    memset(&c, 0, sizeof(c));
    Step(&c, 1000, 5000, 0);
    Check(Step(&c, 1003, 8000, 0) == GCLK_FIRST, "ran, the clock right - right (said)");
    // canpanel 2026-12-02 (VestaHome_0007): an 'A' RMC with the module's old time; one frozen, repeated - never taken
    memset(&c, 0, sizeof(c));
    Step(&c, 1000, 5000, -1191);
    Check(Step(&c, 1000, 8000, -1191) == GCLK_WAIT, "a frozen time - not taken");
    Check(Step(&c, 1000, 11000, -1191) == GCLK_WAIT, "still frozen - not taken");
    memset(&c, 0, sizeof(c));
    Step(&c, 1000, 5000, 100);
    Check(Step(&c, 1005, 8000, 100) == GCLK_WAIT, "2 s too fast - not taken");
    memset(&c, 0, sizeof(c));
    Step(&c, 1000, 5000, 100);
    Check(Step(&c, 1004, 8000, 100) == GCLK_SET, "a second's rounding - taken");
    memset(&c, 0, sizeof(c));
    Step(&c, 1000, 5000, 100);
    Check(Step(&c, 1002, 8000, 100) == GCLK_SET, "a second's rounding the other way - taken");
    memset(&c, 0, sizeof(c));
    Step(&c, 1000, 5000, 100);
    Check(Step(&c, 1001, 8000, 100) == GCLK_WAIT, "2 s too slow - not taken");
    memset(&c, 0, sizeof(c));
    Step(&c, 1000, 0xFFFFFC18, 100);   // 1 s before the tick wraps
    Check(Step(&c, 1003, 2000, 100) == GCLK_SET, "the tick wrapped (49 days) - still runs");
}

static void TestGpsBounds()
{
    GpsClock c;
    memset(&c, 0, sizeof(c));
    Step(&c, 1000, 5000, 30);
    Check(Step(&c, 1003, 8000, 30) == GCLK_FIRST, "+30 s - right");
    Check(Step(&c, 1006, 11000, -30) == GCLK_RIGHT, "-30 s - right");
    Check(Step(&c, 1009, 14000, -31) == GCLK_SET, "-31 s - set");
    memset(&c, 0, sizeof(c));
    Step(&c, 1000, 5000, 31);
    Check(Step(&c, 1003, 8000, 31) == GCLK_SET, "+31 s - set");
}

static void TestGpsAgain()
{
    GpsClock c;
    memset(&c, 0, sizeof(c));
    Step(&c, 1000, 5000, 600);
    Check(Step(&c, 1003, 8000, 600) == GCLK_SET, "set");
    // someone put the clock back (Navitel, by hand): GPS the same - set again only after 5 min
    Check(Step(&c, 1006, 11000, 600) == GCLK_HOLD, "off again at once, GPS the same - held");
    Check(Step(&c, 1003 + 299, 307999, 600) == GCLK_HOLD, "4:59 after - held");
    Check(Step(&c, 1003 + 303, 311000, 600) == GCLK_SET, "5 min after - set again");
    Check(Step(&c, 1003 + 306, 314000, 0) == GCLK_FIRST, "then right");
}

static void TestGpsMoved()
{
    // canpanel 2026-12-02 (VestaHome_0003/0007): set from the module's old time, then the real fix came (the cluster
    // took it) - VestaHome held the wrong time for an hour. The GPS time moving by more than 30 s - set at once.
    GpsClock c;
    memset(&c, 0, sizeof(c));
    Step(&c, 1000, 5000, -1191);
    Check(Step(&c, 1003, 8000, -1191) == GCLK_SET, "the old time - set (it runs, nothing better yet)");
    Check(Step(&c, 1003 + 1191 + 60, 68000, 1191) == GCLK_WAIT, "the real fix: the jump - not steady yet");
    Check(Step(&c, 1003 + 1191 + 63, 71000, 1191) == GCLK_SET, "the real one runs - set at once");
    memset(&c, 0, sizeof(c));
    Step(&c, 1000, 5000, 100);
    Step(&c, 1003, 8000, 100);
    Step(&c, 1006 + 30, 11000, 100);
    Check(Step(&c, 1009 + 30, 14000, 100) == GCLK_HOLD, "the GPS 30 s elsewhere - held");
    memset(&c, 0, sizeof(c));
    Step(&c, 1000, 5000, 100);
    Step(&c, 1003, 8000, 100);
    Step(&c, 1006 - 31, 11000, 100);
    Check(Step(&c, 1009 - 31, 14000, 100) == GCLK_SET, "the GPS 31 s back - set");
}

static SYSTEMTIME At(int y, int mo, int d, int h, int mi, int s)
{
    SYSTEMTIME t;
    memset(&t, 0, sizeof(t));
    t.wYear = (WORD)y;
    t.wMonth = (WORD)mo;
    t.wDay = (WORD)d;
    t.wHour = (WORD)h;
    t.wMinute = (WORD)mi;
    t.wSecond = (WORD)s;
    return t;
}

static void TestGpsCheck()
{
    GpsClock c;
    SYSTEMTIME gt;
    __int64 d = 7;
    memset(&c, 0, sizeof(c));
    Check(GpsClockCheck(&c, 0, 0, 180, 5000, At(2026, 12, 3, 2, 25, 0), &gt, &d) == GCLK_WAIT && d == 7 && !c.have,
          "no GPS date yet - nothing");
    Check(GpsClockCheck(&c, 20261302, 232500, 180, 5000, At(2026, 12, 3, 2, 25, 0), &gt, &d) == GCLK_WAIT && !c.have,
          "month 13 - nothing");
    // 02.12 23:25:00 UTC at UTC+3 = 03.12 02:25:00
    Check(GpsClockCheck(&c, 20261202, 232500, 180, 5000, At(2026, 12, 3, 2, 25, 0), &gt, &d) == GCLK_WAIT && c.have,
          "the first fix - nothing yet");
    Check(Is(gt, 2026, 12, 3, 2, 25, 0) && d == 0, "the zone: the next day, the same time");
    Check(GpsClockCheck(&c, 20261202, 232503, 180, 8000, At(2026, 12, 3, 2, 25, 3), &gt, &d) == GCLK_FIRST,
          "the clock right - said once");
    Check(GpsClockCheck(&c, 20261202, 232506, 180, 11000, At(2026, 12, 3, 2, 25, 6), &gt, &d) == GCLK_RIGHT,
          "right again - not said");
    Check(GpsClockCheck(&c, 20261202, 232509, 180, 14000, At(2026, 12, 3, 2, 24, 0), &gt, &d) == GCLK_SET,
          "the clock 69 s back - set");
    Check(Is(gt, 2026, 12, 3, 2, 25, 9) && d == 69, "set to the GPS time in the zone");
    memset(&c, 0, sizeof(c));
    GpsClockCheck(&c, 20260101, 20000, -300, 5000, At(2026, 1, 1, 2, 0, 0), &gt, &d);
    Check(Is(gt, 2025, 12, 31, 21, 0, 0) && d == -5 * 3600, "UTC-5: the day before");
}

static void TestGpsEdges()   // the limits to the millisecond
{
    GpsClock c;
    static const DWORD kSteady[4] = { 4500, 4501, 4500, 4499 };   // 3 s by GPS: 1.5 s slow / over / fast / over
    static const __int64 kSec[4] = { 3, 3, 6, 6 };
    for (int i = 0; i < 4; i++) {
        memset(&c, 0, sizeof(c));
        Step(&c, 1000, 5000, 100);
        Check((Step(&c, 1000 + kSec[i], 5000 + kSteady[i], 100) == GCLK_SET) == (i % 2 == 0), "1.5 s off the ticks");
    }
    memset(&c, 0, sizeof(c));
    Step(&c, 1000, 5000, 600);
    Step(&c, 1003, 8000, 600);
    Check(Step(&c, 1003 + 300, 308000, 600) == GCLK_SET, "just 5 min after the set - set");
    for (int i = 0; i < 2; i++) {   // the GPS 30.001 s / 30 s elsewhere since the set
        memset(&c, 0, sizeof(c));
        Step(&c, 1000, 5000, 100);
        Step(&c, 1003, 8000, 100);
        Step(&c, 1046, 21000, 100);
        Check(Step(&c, 1050, 24999 + i, 100) == (i ? GCLK_HOLD : GCLK_SET), "the GPS moved by 30 s");
    }
}

// "Защита от ложного GPS" (the user 2026-12-10: a jammed or false GPS made the clock jump, the date back to 2005):
// fixes every 3 s from GPS time t, tick k, n of them, the clock off by d; the last one's answer
static int Run(GpsClock* c, __int64 t, DWORD k, int n, __int64 d)
{
    int how = GCLK_WAIT;
    for (int i = 0; i < n; i++)
        how = Step(c, t + 3 * i, k + 3000 * i, d);
    return how;
}

static void Guarded(GpsClock* c, bool trusted, __int64 floorSec)
{
    memset(c, 0, sizeof(*c));
    c->guard = true;
    c->trusted = trusted;
    c->floorSec = floorSec;
}

static void TestGpsGuard()
{
    GpsClock c;
    const __int64 F = 1000000, kDay = 86400;
    for (int i = 0; i < 4; i++) {   // the clock right this start: 10 min either way, no more
        static const __int64 kD[4] = { 600, 601, -600, -601 };
        Guarded(&c, true, F);
        Check(Run(&c, F, 5000, 2, kD[i]) == (i % 2 ? GCLK_REFUSED : GCLK_SET), "trusted: 10 min at most");
    }
    Guarded(&c, true, F);
    Check(Run(&c, F + kDay, 5000, 60, kDay) == GCLK_REFUSED, "trusted: a day off - never, however long it runs");
    // after the start (the clock raised to the saved time): the GPS not before it, at most 30 days after, 2 min steady
    Guarded(&c, false, F);
    Check(Run(&c, F + kDay, 5000, 40, kDay) == GCLK_REFUSED, "a day after the saved time, run 117 s - not yet");
    Check(Step(&c, F + kDay + 120, 5000 + 120000, kDay) == GCLK_SET && c.trusted, "run 120 s - set, trusted then");
    Check(Step(&c, F + kDay + 123, 5000 + 123000, kDay + 700) == GCLK_REFUSED, "trusted after it: 10 min again");
    Guarded(&c, false, F);
    Check(Run(&c, F - 10, 5000, 50, -kDay) == GCLK_REFUSED, "before the saved time (2005) - never");
    for (int i = 0; i < 2; i++) {
        Guarded(&c, false, F);
        Check(Run(&c, F + 30 * kDay + i - 120, 5000, 41, 30 * kDay) == (i ? GCLK_REFUSED : GCLK_SET),
              "30 days after the saved time - yes, a second more - no");
    }
    Guarded(&c, false, F);
    Check(Run(&c, F - 120, 5000, 41, -kDay) == GCLK_SET, "just the saved time (its last second) - yes");
    Guarded(&c, false, 0);
    Check(Run(&c, F, 5000, 41, kDay) == GCLK_SET, "nothing saved yet: 2 min steady is enough");
    Guarded(&c, false, F);
    Check(Run(&c, F, 5000, 2, 599) == GCLK_SET, "after the start, 10 min off: at once");
    Guarded(&c, false, F);
    Run(&c, F + kDay, 5000, 35, kDay);   // 102 s steady, then the GPS time jumps (not as the ticks): run anew
    Check(Run(&c, F + kDay + 500, 5000 + 105000, 20, kDay) == GCLK_REFUSED, "a jump starts the 2 min again");
    Guarded(&c, false, F);
    Check(Run(&c, F, 5000, 2, 20) == GCLK_FIRST && c.trusted, "found right (30 s) - trusted");
    memset(&c, 0, sizeof(c));
    Check(Run(&c, F - 10, 5000, 2, -kDay) == GCLK_SET, "the guard off: any time taken, as before");
    // the clock set not by us (Navitel's own GPS time) while trusted; the saved time at the start
    Check(!ClockJumped(1000, 1600, 600) && ClockJumped(1000, 1601, 600) && ClockJumped(1000, 399, 600) &&
          !ClockJumped(1000, 400, 600), "a jump: more than 10 min from where the ticks put it");
    Check(ClockBelowSaved(999, 1000) && !ClockBelowSaved(1000, 1000) && !ClockBelowSaved(5, 0) && ClockBelowSaved(0, 1),
          "below the saved time: raised to it (none saved - never)");
}

// The date by hand ("General", the user 2026-12-15: a unit without GPS and net showed 2 January after each start):
// day, month, year stepped; the day kept within its month; a year before the build's - the build's at once.
static bool DateIs(const SYSTEMTIME& t, int y, int mo, int d)
{
    return t.wYear == y && t.wMonth == mo && t.wDay == d;
}

static SYSTEMTIME Day(int y, int mo, int d)
{
    SYSTEMTIME t;
    memset(&t, 0, sizeof(t));
    t.wYear = (WORD)y;
    t.wMonth = (WORD)mo;
    t.wDay = (WORD)d;
    t.wHour = 11;
    t.wMinute = 43;
    return t;
}

static void TestDateStep()
{
    SYSTEMTIME t = Day(2026, 12, 15);
    DateStep(&t, DSTEP_DAY, 1, 2026);
    Check(DateIs(t, 2026, 12, 16) && t.wHour == 11 && t.wMinute == 43, "day +1, the time kept");
    t = Day(2026, 12, 31);
    DateStep(&t, DSTEP_DAY, 1, 2026);
    Check(DateIs(t, 2026, 12, 1), "day past the month's last - to the 1st (the month stays)");
    t = Day(2026, 2, 1);
    DateStep(&t, DSTEP_DAY, -1, 2026);
    Check(DateIs(t, 2026, 2, 28), "day before the 1st - to February's last");
    t = Day(2028, 2, 1);
    DateStep(&t, DSTEP_DAY, -1, 2026);
    Check(DateIs(t, 2028, 2, 29), "a leap year's February: 29 days");
    t = Day(2026, 1, 31);
    DateStep(&t, DSTEP_MONTH, 1, 2026);
    Check(DateIs(t, 2026, 2, 28), "month +1 from 31.01 - the day cut to February's");
    t = Day(2026, 12, 5);
    DateStep(&t, DSTEP_MONTH, 1, 2026);
    Check(DateIs(t, 2026, 1, 5), "month past December - January (the year stays)");
    t = Day(2026, 1, 5);
    DateStep(&t, DSTEP_MONTH, -1, 2026);
    Check(DateIs(t, 2026, 12, 5), "month before January - December");
    t = Day(2026, 4, 30);
    DateStep(&t, DSTEP_MONTH, 1, 2026);
    Check(DateIs(t, 2026, 5, 30), "month +1 - the day kept when it fits");
    t = Day(2005, 1, 2);
    DateStep(&t, DSTEP_YEAR, -1, 2026);
    Check(DateIs(t, 2026, 1, 2), "a year before the build's (the MCU's 2005) - the build's year by any arrow");
    t = Day(2026, 6, 1);
    DateStep(&t, DSTEP_YEAR, 1, 2026);
    Check(DateIs(t, 2027, 6, 1), "year +1");
    DateStep(&t, DSTEP_YEAR, -1, 2026);
    DateStep(&t, DSTEP_YEAR, -1, 2026);
    Check(DateIs(t, 2026, 6, 1), "year not below the build's");
    t = Day(2099, 6, 1);
    DateStep(&t, DSTEP_YEAR, 1, 2026);
    Check(DateIs(t, 2099, 6, 1), "year not past 2099");
    t = Day(2028, 2, 29);
    DateStep(&t, DSTEP_YEAR, 1, 2026);
    Check(DateIs(t, 2029, 2, 28), "29.02 a year on - 28.02");
    t = Day(2026, 3, 3);
    DateStep(&t, 7, 1, 2026);
    Check(DateIs(t, 2026, 3, 3), "an unknown field - nothing");
    static const int kLast[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    for (int mo = 1; mo <= 12; mo++) {
        t = Day(2026, mo, 1);
        DateStep(&t, DSTEP_DAY, -1, 2026);
        char what[48];
        sprintf(what, "month %d: %d days", mo, kLast[mo - 1]);
        Check(DateIs(t, 2026, mo, kLast[mo - 1]), what);
    }
    t = Day(2027, 2, 1);
    DateStep(&t, DSTEP_DAY, -1, 2026);
    Check(DateIs(t, 2027, 2, 28), "2027 not a leap year");
    Check(BuildYear("Dec 15 2026") == 2026 && BuildYear("Jan  2 2031") == 2031, "the build's year from __DATE__");
}

int main()
{
    TestGpsGuard();
    TestMcu();
    TestHttp();
    TestGpsSteady();
    TestGpsBounds();
    TestGpsAgain();
    TestGpsMoved();
    TestGpsCheck();
    TestGpsEdges();
    TestDateStep();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
