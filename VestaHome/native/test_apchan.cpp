// test_apchan.cpp - the access point's channel (apchan.h) on the PC. build: test_apchan.bat
#include <stdio.h>
#include "apchan.h"

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

struct Net { int ch, rssi; };

static int Pick(const Net* n, int count)
{
    ApScan s = { 0 };
    for (int i = 0; i < count; i++)
        ApScanAdd(&s, n[i].ch, n[i].rssi);
    return ApChannelPick(s);
}

int main()
{
    Check(Pick(NULL, 0) == 6, "nothing seen: the firmware's 6");
    Net on6[] = { { 6, -60 } };
    Check(Pick(on6, 1) == 1, "6 taken: 1, the first free");
    Net on16[] = { { 6, -60 }, { 1, -70 } };
    Check(Pick(on16, 2) == 11, "1 and 6 taken: 11");
    Net on1[] = { { 1, -50 }, { 11, -50 } };
    Check(Pick(on1, 2) == 6, "6 free: kept");
    Net all[] = { { 1, -50 }, { 6, -60 }, { 11, -80 } };
    Check(Pick(all, 3) == 11, "all taken: the weakest neighbour");
    Net many[] = { { 1, -80 }, { 1, -80 }, { 1, -80 }, { 6, -60 }, { 11, -70 } };
    Check(Pick(many, 5) == 11, "several weak ones load a channel more than one stronger");
    Net between[] = { { 3, -50 }, { 11, -80 } };
    Check(Pick(between, 2) == 11, "a network on 3 disturbs both 1 and 6");
    Net edge[] = { { 6, -60 }, { 2, -60 }, { 11, -60 } };
    Check(Pick(edge, 3) == 1, "four channels off: a fifth of the load");
    Net same[] = { { 1, -60 }, { 6, -60 }, { 11, -60 } };
    Check(Pick(same, 3) == 6, "all alike: 6 kept");
    Net faint[] = { { 6, -95 }, { 6, -120 }, { 0, -40 }, { 36, -40 } };
    Check(Pick(faint, 4) == 6, "too faint, unknown and 5 GHz networks: not counted");
    Net near95[] = { { 6, -94 } };
    Check(Pick(near95, 1) == 1, "a network just heard counts");
    printf("apchan: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
