// test_camdelay.cpp - the rear camera's delay for a lever that passes "R" (camdelay.h) on the PC (test_camdelay.bat).
#include <stdio.h>
#include "camdelay.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static bool Reverse(CamDelay* d, unsigned long* t, unsigned long ms)   // one reverse so long; kept?
{
    CamDelayStep(d, true, *t += 10000);
    return CamDelayStep(d, false, *t += ms);
}

static void Modes()
{
    CamDelay d;
    CamDelayInit(&d, 0);
    Check(!CamDelayShow(&d, CD_NONE, 5000), "no reverse: no camera");
    CamDelayStep(&d, true, 5000);
    Check(CamDelayShow(&d, CD_NONE, 5000) && CamDelayShow(&d, CD_AUTO, 5000), "none, auto of a plain car: at once");
    Check(!CamDelayShow(&d, CD_1S, 5999) && CamDelayShow(&d, CD_1S, 6000), "1 s");
    Check(!CamDelayShow(&d, CD_2S, 6999) && CamDelayShow(&d, CD_2S, 7000), "2 s");
    Check(!CamDelayStep(&d, true, 9000) && CamDelayShow(&d, CD_2S, 9000), "the same reverse goes on");
    CamDelayStep(&d, false, 9500);
    Check(!CamDelayShow(&d, CD_NONE, 9500), "over: closed at once");
}

static void Auto()
{
    CamDelay d;
    unsigned long t = 100000;
    CamDelayInit(&d, 0);
    Check(!Reverse(&d, &t, 1500) && !d.bits, "a reverse of 1.5 s: not a pass, not kept");
    bool kept = true;
    for (int i = 0; i < kCamPassOn - 1; i++)
        kept = kept && Reverse(&d, &t, 1499);
    Check(kept && !d.on && d.bits == 7, "three passes: kept, not enough");
    Check(!Reverse(&d, &t, 8000) && !d.on, "a true reverse between them");
    Check(Reverse(&d, &t, 700) && d.on && d.bits == 0x1D, "the fourth: the delay on");
    CamDelayStep(&d, true, t += 5000);
    Check(!CamDelayShow(&d, CD_AUTO, t + 1499) && CamDelayShow(&d, CD_AUTO, t + 1500), "auto: 1.5 s");
    Check(CamDelayShow(&d, CD_NONE, t), "... not with the delay off by hand");
    Check(!CamDelayStep(&d, false, t += 500), "on: more passes are not written");
    int n = 0;
    while (d.on && n < 40) {
        bool k = Reverse(&d, &t, 9000);
        Check(k == !d.on, "true ones: written only as the delay goes off");
        n++;
    }
    Check(n > 8 && n <= kCamPasses && CamPassCount(d.bits) == kCamPassOff, "off once one pass is left of the twelve");
}

static void Kept()
{
    CamDelay d;
    CamDelayInit(&d, 0xF);
    Check(d.on && !d.rev, "kept: four passes - on from the start");
    CamDelayInit(&d, 0x7);
    Check(!d.on, "kept: three - off");
    CamDelayInit(&d, 0xFFFFF007);
    Check(d.bits == 7 && !d.on, "kept: only twelve bits taken");
}

int main()
{
    Modes();
    Auto();
    Kept();
    printf("test_camdelay: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
