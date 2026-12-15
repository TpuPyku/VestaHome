// panhealth.h - the BT modem's check each minute (vh_gps.inc PanHealth): two failed in a row - off and on in 3 s
// (2026-11-02: the phone's internet stood still under load, back after off / on). When that did not help - the next
// checks failed again (VL13 2026-12-13: every 2 min a drop for nothing, the link the same) - the next off / on waits
// twice as many failed checks: 2, 4, 8, then 16 (about 16 min). A good check forgets it all. Tested by test_panhealth.
#ifndef PANHEALTH_H
#define PANHEALTH_H

struct PanHealth {
    int fails;    // failed checks in a row
    int misses;   // offs / ons in a row with no good check after them (0..3)
};

// One check's result: true - turn the modem off and on now.
static bool PanHealthStep(PanHealth* h, bool ok)
{
    if (ok) {
        h->fails = 0;
        h->misses = 0;
        return false;
    }
    if (++h->fails < 2 << h->misses)
        return false;
    h->fails = 0;
    if (h->misses < 3)
        h->misses++;
    return true;
}

#endif
