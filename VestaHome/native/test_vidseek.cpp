// test_vidseek.cpp - where a video seek goes (vidseek.cpp) on the PC (test_vidseek.bat).
#include <windows.h>
#include <stdio.h>
#include <math.h>
#include "vidseek.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static bool Near(double a, double b)
{
    return fabs(a - b) < 1e-6;
}

int main()
{
    Check(Near(VidSeekBar(600, 10, 20), 300), "the bar's middle of 10 min: 5 min");
    Check(Near(VidSeekBar(600, 0, 20), 0), "the bar's first zone: the start");
    Check(Near(VidSeekBar(600, 19, 20), 570), "the bar's last zone: 95 %");
    Check(Near(VidSeekBar(30, 19, 20), 28), "a 30 s clip, the last zone (28.5 s): kept 2 s off the end");
    Check(Near(VidSeekBar(1, 10, 20), 0), "a clip shorter than the room: the start");
    Check(Near(VidSeekBar(10, 1, 20), 0.5), "a 10 s clip, the second zone: half a second (not rounded to the start)");
    Check(Near(VidSeekBar(0, 10, 20), -1), "the length not known: -1, no seek");
    Check(Near(VidSeekBar(-1, 10, 20), -1), "a length below zero: -1, no seek");
    // the wheel's keys as 10 s on / back (the user 2026-12-28)
    Check(Near(VidSeekStep(600, 100, 10), 110) && Near(VidSeekStep(600, 100, -10), 90), "the wheel: 10 s on, back");
    Check(Near(VidSeekStep(600, 4, -10), 0), "the wheel: back past the start - the start");
    Check(Near(VidSeekStep(600, 595, 10), 598), "the wheel: on past the end - 2 s off it");
    Check(Near(VidSeekStep(0, 100, 10), -1), "the wheel: the length not known - no seek");
    // the bar dragged (the tester 2026-12-09: "the bar is very hard to move with a finger"): the finger's x on it
    Check(VidBarK(400, 80, 640) == 320, "the bar's middle: half of it");
    Check(VidBarK(80, 80, 640) == 0 && VidBarK(20, 80, 640) == 0, "at or left of its start: 0");
    Check(VidBarK(720, 80, 640) == 640 && VidBarK(790, 80, 640) == 640, "at or right of its end: all of it");
    Check(Near(VidSeekBar(600, VidBarK(400, 80, 640), 640), 300), "the middle of 10 min: 5 min");
    // parked and on again (the tester 2026-12-09: after the start the video stayed black, no bar)
    Check(VidParkStep(false, true, true, true) == VPS_UNPARK, "the start: parked, no window yet, shown - opened");
    Check(VidParkStep(true, true, true, true) == VPS_UNPARK, "back on its screen: opened from its place");
    Check(VidParkStep(true, true, false, false) == VPS_PARK, "its screen left: parked");
    Check(VidParkStep(true, true, false, true) == VPS_NONE, "parked and not shown: stays");
    Check(VidParkStep(true, true, true, false) == VPS_NONE, "playing on its screen: goes on");
    Check(VidParkStep(true, false, false, false) == VPS_NONE, "nothing open: nothing");
    Check(VidParkStep(false, false, true, false) == VPS_NONE, "no window, nothing parked: nothing");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
