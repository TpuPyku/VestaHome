// When the loader gives VestaHome up for the stock shell (the user 2026-12-03: only when VestaHome really fell, not
// after quick reboots of the unit or the battery off in its first minute). Two fuses, one small file (VestaStub.cnt
// beside the loader, text "crashes unseen running code", e.g. "1 0 1 C0000005"):
//   - crashes: the loader SAW VestaHome end before its minute with a code that is not a normal one (0 - closed
//     itself, 3 - "Выход"), or could not start it; 3 in a row -> the stock shell;
//   - unseen: VestaHome hung or reset the whole unit - the loader never sees the end: "running" is set before each
//     start and cleared when it lived its minute or when an end was seen; still set at the next boot = that boot
//     ended unseen within the first minute; 10 boots in a row -> the stock shell;
//   - code: the last crash's code (for the log).
// A lived minute zeroes both rows. The old file (one number: the starts that did not live a minute) is read as the
// crashes. Pure: the file's reading and writing are the loader's (stub.cpp).
#ifndef STUBCOUNT_H
#define STUBCOUNT_H
#include <stdio.h>
#include <stdlib.h>

struct StubCnt {
    int crashes;          // seen falls before the minute, in a row
    int unseen;           // boots in a row that ended unseen within VestaHome's first minute
    int running;          // 1: VestaHome started, not yet lived its minute, no end seen
    unsigned long code;   // the last crash's exit code (or the start's error)
};

enum { STUB_GO, STUB_CRASHES, STUB_UNSEEN };   // the verdict: VestaHome / the stock shell and why
static const int kStubMaxCrashes = 3;
static const int kStubMaxUnseen = 10;

static int StubCntNum(char** e)   // the next decimal field; a negative one or none - 0
{
    long x = strtol(*e, e, 10);
    return x > 0 ? (int)x : 0;
}

static StubCnt StubCntParse(const char* text)
{
    StubCnt s;
    char* e = (char*)text;
    s.crashes = StubCntNum(&e);
    s.unseen = StubCntNum(&e);
    s.running = StubCntNum(&e) ? 1 : 0;
    s.code = strtoul(e, NULL, 16);
    return s;
}

// Into out (size bytes); the length, 0 when it does not fit
static int StubCntFormat(const StubCnt& s, char* out, int size)
{
    int n = _snprintf(out, size, "%d %d %d %lX", s.crashes, s.unseen, s.running, s.code);
    if ((unsigned)n >= (unsigned)size) {   // (-1: cut; size: no room for the 0)
        out[0] = 0;
        return 0;
    }
    return n;
}

// VestaHome's end as the loader saw it: gotCode false - the code not got (the process vanished)
static bool StubCntIsCrash(bool gotCode, unsigned long code)
{
    return !gotCode || (code != 0 && code != 3);
}

static int StubCntVerdict(const StubCnt& s)
{
    if (s.crashes >= kStubMaxCrashes)
        return STUB_CRASHES;
    return s.unseen >= kStubMaxUnseen ? STUB_UNSEEN : STUB_GO;
}

// At the boot: the previous boot left "running" - it ended unseen within the first minute
static void StubCntBoot(StubCnt* s)
{
    s->unseen += s->running;
    s->running = 0;
}

// The MCU's host before an update of this boot? Not when the boot ends in the stock shell (shellAsked: its flags), s: the
// file as read
static bool StubHostEarly(bool shellAsked, StubCnt s)
{
    StubCntBoot(&s);
    return !shellAsked && StubCntVerdict(s) == STUB_GO;
}

static void StubCntStart(StubCnt* s)
{
    s->running = 1;
}

static void StubCntLived(StubCnt* s)
{
    s->crashes = 0;
    s->unseen = 0;
    s->running = 0;
}

// Closed for an update (VestaHomeInstall): neither a fall nor a lived minute
static void StubCntPause(StubCnt* s)
{
    s->running = 0;
}

// The loader saw VestaHome end; lived: after its minute (counted already)
static void StubCntEnd(StubCnt* s, bool lived, bool gotCode, unsigned long code)
{
    s->running = 0;
    if (lived)
        return;
    if (!StubCntIsCrash(gotCode, code)) {
        s->crashes = 0;
        return;
    }
    s->crashes++;
    s->code = code;
}

static void StubCntFailedStart(StubCnt* s, unsigned long err)
{
    s->running = 0;
    s->crashes++;
    s->code = err;
}

#endif
