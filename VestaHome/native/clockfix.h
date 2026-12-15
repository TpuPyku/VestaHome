// clockfix.h: the clock on a unit without GPS time (the user 2026-11-20: a car first with the screenless unit - no
// GPS lines in the CAN module's stream, the MCU's clock 02.01.2005 after each engine off). Pure, header only: VestaStub
// (the MCU's 0x3901) and VestaHome (the net's date) include it.
#ifndef CLOCKFIX_H
#define CLOCKFIX_H

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

enum { MCLK_NONE, MCLK_TIME, MCLK_FULL };

// The MCU's clock message 0x3901, its data d (7 bytes: 00, hour, minute, second, year - 2000, month, day); sysYear -
// the system clock's year now. MCLK_FULL: all of t; MCLK_TIME: the date is not a real one (year < 2020) and the system's
// is not either - only t's hour, minute, second (the date stays); MCLK_NONE: nothing to take.
static bool ClockDayOk(int h, int m, int s)
{
    return (unsigned)h < 24 && (unsigned)m < 60 && (unsigned)s < 60;
}

static int McuClock(const unsigned char* d, int sysYear, SYSTEMTIME* t)
{
    if (!ClockDayOk(d[1], d[2], d[3]))
        return MCLK_NONE;
    bool date = d[4] >= 20 && d[5] >= 1 && d[5] <= 12 && d[6] >= 1 && d[6] <= 31;
    if (!date && sysYear >= 2020)
        return MCLK_NONE;
    t->wHour = d[1];
    t->wMinute = d[2];
    t->wSecond = d[3];
    t->wMilliseconds = 0;
    if (!date)
        return MCLK_TIME;
    t->wYear = (WORD)(2000 + d[4]);
    t->wMonth = d[5];
    t->wDay = d[6];
    return MCLK_FULL;
}

static int HttpMonth(const char* mon)   // "Jan" -> 1 .. "Dec" -> 12; 0 - not one
{
    static const char kMon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char* at = strstr(kMon, mon);
    return at && (at - kMon) % 3 == 0 ? (int)(at - kMon) / 3 + 1 : 0;
}

// An HTTP Date header's value (RFC 1123: "Sun, 06 Nov 1994 08:49:37 GMT") -> t (UTC); false - not that.
static bool HttpDate(const char* s, SYSTEMTIME* t)
{
    char wd[4], mon[4], zone[4];
    int day, year, h, m, sec;
    if (sscanf(s, " %3[A-Za-z], %d %3s %d %d:%d:%d %3s", wd, &day, mon, &year, &h, &m, &sec, zone) != 8 ||
        strcmp(zone, "GMT"))
        return false;
    int month = HttpMonth(mon);
    if (!month || day < 1 || day > 31 || !ClockDayOk(h, m, sec > 59 ? sec - 1 : sec))
        return false;
    memset(t, 0, sizeof(*t));
    t->wYear = (WORD)year;
    t->wMonth = (WORD)month;
    t->wDay = (WORD)day;
    t->wHour = (WORD)h;
    t->wMinute = (WORD)m;
    t->wSecond = (WORD)(sec > 59 ? 59 : sec);   // (a leap second, 60)
    return true;
}

// The clock from GPS (the user 2026-12-03: when the cluster had the right time at the start VestaHome had it too,
// when it got it later VestaHome never did). canpanel 2026-12-02: the first 'A' RMC after a start may carry the
// module's old time (VestaHome_0007: 20 min back, _0003: 457 days back), and the one check counted for an hour - the
// real fix that came a minute later was never looked at. Now: a GPS time is taken only when it runs as the ticks do
// (two fixes 3 s and more apart), it is compared at each such fix; after a set, the clock off again is set again only
// 5 min later (someone else set it: Navitel, by hand) - at once when the GPS time itself moved by more than 30 s
// (the module's old time, then the real one).
// "Защита от ложного GPS" (guard; the user 2026-12-10: a jammed or false GPS made the clock jump, the date back to
// 2005): GCLK_REFUSED - the GPS time not taken (GpsGuardTakes).
enum { GCLK_WAIT, GCLK_FIRST, GCLK_RIGHT, GCLK_HOLD, GCLK_SET, GCLK_REFUSED };   // GCLK_FIRST: right, the first time

struct GpsClock {           // all 0 at the start and after the zone changed
    bool    have, set, right;
    __int64 refSec, setSec; // the GPS time (s) of the last compared fix / of the set
    DWORD   refFix, setFix; // their ticks
    DWORD   runFrom;        // the tick the GPS time has run as the ticks since
    bool    guard;          // the caller's: the guard on
    bool    trusted;        // the clock is right this start (the net, by hand, GPS found it right or set it)
    __int64 floorSec;       // the caller's: the time saved last (s, as refSec; 0 - none)
};

enum { kGuardStepSec = 600,        // trusted: the GPS moves the clock by 10 min at most
       kGuardRunMs = 120000,       // not trusted (after the start): the GPS time run steady 2 min ...
       kGuardDays = 30 };          // ... not before the saved time, at most 30 days after it

// The guard: may a GPS time (gps, s; diff - it minus the clock) set the clock; runMs - it ran as the ticks so long.
static bool GpsGuardTakes(bool trusted, __int64 diff, __int64 gps, __int64 floorSec, DWORD runMs)
{
    if (diff >= -kGuardStepSec && diff <= kGuardStepSec)
        return true;
    if (trusted || runMs < kGuardRunMs)
        return false;
    return !floorSec || (gps >= floorSec && gps - floorSec <= (__int64)kGuardDays * 86400);
}

// The clock moved not as the ticks did: now more than lim s from where they put it (expected).
static bool ClockJumped(__int64 expected, __int64 now, __int64 lim)
{
    return now - expected > lim || expected - now > lim;
}

// The clock at the start before the time saved last (the MCU's reset, 2005): raised to it. saved 0 - none.
static bool ClockBelowSaved(__int64 now, __int64 saved)
{
    return saved > 0 && now < saved;
}

// The GPS time ran as the ticks did since (sec0, fix0), give or take lim ms.
static bool GpsClockRan(__int64 sec, DWORD fix, __int64 sec0, DWORD fix0, __int64 lim)
{
    __int64 d = (sec - sec0) * 1000 - (__int64)(DWORD)(fix - fix0);
    return d >= -lim && d <= lim;
}

static bool GpsClockSteady(GpsClock* c, __int64 sec, DWORD fix)
{
    if (c->have && fix - c->refFix < 3000)
        return false;
    bool steady = c->have && GpsClockRan(sec, fix, c->refSec, c->refFix, 1500);
    if (!steady)
        c->runFrom = fix;   // (a run starts here)
    c->have = true;
    c->refSec = sec;
    c->refFix = fix;
    return steady;
}

// A fix: sec - its GPS time (s, any epoch), fix - its tick, diff - the GPS time minus the clock (s). GCLK_SET: set it.
static int GpsClockStep(GpsClock* c, __int64 sec, DWORD fix, __int64 diff)
{
    if (!GpsClockSteady(c, sec, fix))
        return GCLK_WAIT;
    if (diff >= -30 && diff <= 30) {
        bool first = !c->right;
        c->right = c->trusted = true;
        return first ? GCLK_FIRST : GCLK_RIGHT;
    }
    if (c->guard && !GpsGuardTakes(c->trusted, diff, sec, c->floorSec, fix - c->runFrom))
        return GCLK_REFUSED;
    if (c->set && fix - c->setFix < 300000 && GpsClockRan(sec, fix, c->setSec, c->setFix, 30000))
        return GCLK_HOLD;
    c->set = c->trusted = true;
    c->setSec = sec;
    c->setFix = fix;
    return GCLK_SET;
}

// The fix's date (yyyymmdd, 0 = none) and time (hhmmss, UTC) in the zone (tzMin): *t and as 100 ns (FILETIME); false -
// not a time.
static bool GpsLocal(int date, int time, int tzMin, SYSTEMTIME* t, __int64* ft)
{
    memset(t, 0, sizeof(*t));
    t->wYear = (WORD)(date / 10000);
    t->wMonth = (WORD)(date / 100 % 100);
    t->wDay = (WORD)(date % 100);
    t->wHour = (WORD)(time / 10000);
    t->wMinute = (WORD)(time / 100 % 100);
    t->wSecond = (WORD)(time % 100);
    if (!date || !SystemTimeToFileTime(t, (FILETIME*)ft))
        return false;
    *ft += (__int64)tzMin * 600000000;
    return FileTimeToSystemTime((FILETIME*)ft, t) != 0;
}

// The fix (date, time as GpsLocal; fix - its tick) against the clock now (local): GCLK_*; *gt - the GPS time in the
// zone, *diff - it minus now (s). A fix not fresh does not run (its tick the same) - GCLK_WAIT.
static int GpsClockCheck(GpsClock* c, int date, int time, int tzMin, DWORD fix, const SYSTEMTIME& now, SYSTEMTIME* gt,
                         __int64* diff)
{
    __int64 a, b;
    if (!GpsLocal(date, time, tzMin, gt, &a) || !SystemTimeToFileTime(&now, (FILETIME*)&b))
        return GCLK_WAIT;
    *diff = (a - b) / 10000000;
    return GpsClockStep(c, a / 10000000, fix, *diff);
}

// The date by hand ("General", the user 2026-12-15: a unit without GPS and net - 2 January after each start):
// field DSTEP_* stepped by dir, the day kept within its month, the time untouched; the year within minYear (the
// build's: no real date is older) .. 2099, a year before it (the MCU's 2005) - minYear by either arrow.
enum { DSTEP_DAY, DSTEP_MONTH, DSTEP_YEAR };

static int MonthDays(int y, int mo)   // (years 2001 .. 2099 only: every 4th a leap one)
{
    static const int kDays[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    return mo == 2 && y % 4 == 0 ? 29 : kDays[mo - 1];
}

static void DateStep(SYSTEMTIME* t, int field, int dir, int minYear)
{
    int y = t->wYear, mo = t->wMonth, d = t->wDay;
    if (field == DSTEP_DAY)
        d = (d - 1 + dir + MonthDays(y, mo)) % MonthDays(y, mo) + 1;
    else if (field == DSTEP_MONTH)
        mo = (mo - 1 + dir + 12) % 12 + 1;
    else if (field == DSTEP_YEAR)
        y = y < minYear ? minYear : y + dir < minYear ? minYear : y + dir > 2099 ? 2099 : y + dir;
    else
        return;
    t->wYear = (WORD)y;
    t->wMonth = (WORD)mo;
    t->wDay = (WORD)(d > MonthDays(y, mo) ? MonthDays(y, mo) : d);
}

// The year of __DATE__ ("Dec 15 2026": always that form).
static int BuildYear(const char* date)
{
    return atoi(date + 7);
}

#endif
