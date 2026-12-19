// VestaHome alive but hung (the plan's "variant A", 2026-12-19): the loader asks VestaHome's window (WM_NULL with a
// timeout) every kHangProbeMs; no answer for kHangLimitMs in a row -> VestaHome ended (TerminateProcess with
// kHangCode) and treated as a fall: in its first minute counted by the crashes fuse (stubcount.h: 3 -> the stock
// shell, the file kept), later only started again. The guard against a loop of later hangs: kHangKillsMax kills
// within kHangKillsWindowMs -> the stock shell for this boot only (not written: the next boot VestaHome again).
// Not asked: before its window has been seen visible once (startup), and while the installer works for it (the
// mutexes "VestaHomeUpdate" - files replaced - and "VestaHomeArm" - VestaHome waits for "vh-arm" up to 90 s with its
// window not answering). Pure: the window, the time and the mutexes are the loader's (stub.cpp).
#ifndef STUBHANG_H
#define STUBHANG_H

static const unsigned long kHangProbeMs = 10000;         // the window asked this often
static const unsigned long kHangAnswerMs = 5000;         // one question's wait
static const unsigned long kHangLimitMs = 30000;         // no answer this long in a row: hung
static const unsigned long kHangCode = 0x48414E47;       // VestaHome's exit code when ended for a hang ("HANG")
static const int kHangKillsMax = 3;                      // that many hang kills ...
static const unsigned long kHangKillsWindowMs = 600000;  // ... within 10 minutes: the stock shell for this boot

struct StubHang {
    bool seen;                  // the window seen visible once (asked from then on)
    bool hung;                  // the last questions went unanswered
    unsigned long since;        // since then (the first unanswered question's start)
    int kills;                  // the hang kills of this boot, the last kHangKillsMax kept
    unsigned long at[3];        // their times, oldest first
};

static void StubHangInit(StubHang* h)   // a new VestaHome (the kills of the boot kept)
{
    h->seen = false;
    h->hung = false;
    h->since = 0;
}

// How long the loader waits for VestaHome's end before the next look: the question's period, or less up to its minute
static unsigned long StubHangWaitMs(bool lived, unsigned long elapsed, unsigned long okMs)
{
    if (lived || elapsed + kHangProbeMs <= okMs)
        return kHangProbeMs;
    return elapsed >= okMs ? 0 : okMs - elapsed;
}

// One question's outcome at `now` (its start): visible - the window seen so; busy - the installer's mutex held;
// answered - WM_NULL came back in time. true: hung kHangLimitMs - end it.
static bool StubHangProbe(StubHang* h, unsigned long now, bool visible, bool busy, bool answered)
{
    h->seen = h->seen || visible;
    if (!h->seen || busy || answered) {
        h->hung = false;
        return false;
    }
    if (!h->hung) {
        h->hung = true;
        h->since = now;
    }
    return now - h->since >= kHangLimitMs;
}

// A hang kill at `now`; true: kHangKillsMax of them within kHangKillsWindowMs - the stock shell for this boot
static bool StubHangKilled(StubHang* h, unsigned long now)
{
    if (h->kills == kHangKillsMax) {
        h->at[0] = h->at[1];
        h->at[1] = h->at[2];
        h->kills--;
    }
    h->at[h->kills++] = now;
    return h->kills == kHangKillsMax && now - h->at[0] < kHangKillsWindowMs;
}

#endif
