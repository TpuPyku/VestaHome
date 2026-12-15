// panhealth.h: the BT modem's check each minute - when it is turned off and on again.
#include "panhealth.h"
#include <stdio.h>

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static int Fails(PanHealth* h, int n)   // n failed checks: the index (1-based) of the last that asks off / on, 0 none
{
    int at = 0;
    for (int i = 1; i <= n; i++)
        if (PanHealthStep(h, false))
            at = i;
    return at;
}

int main()
{
    PanHealth h = { 0, 0 };
    Check(!PanHealthStep(&h, false) && PanHealthStep(&h, false), "two failed in a row: off and on (as before)");
    Check(h.fails == 0 && h.misses == 1, "counted: one off / on not followed by a good check yet");
    // VL13 2026-12-13: after each off / on the next checks failed again - every 2 min the modem dropped for nothing
    Check(Fails(&h, 4) == 4 && h.misses == 2, "the off / on did not help: the next one after 4 failed");
    Check(Fails(&h, 8) == 8 && h.misses == 3, "then after 8");
    Check(Fails(&h, 16) == 16 && h.misses == 3, "then each 16 (about 16 min), no longer");
    Check(Fails(&h, 15) == 0, "not before the 16th");
    Check(!PanHealthStep(&h, true) && h.fails == 0 && h.misses == 0, "a good check: all forgotten");
    Check(!PanHealthStep(&h, false) && PanHealthStep(&h, false), "and two failed are enough again");
    PanHealth g = { 1, 0 };
    Check(!PanHealthStep(&g, true) && !PanHealthStep(&g, false) && PanHealthStep(&g, false),
          "a failed one, a good one: the misses start again");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
