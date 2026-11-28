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
    Check(Near(VidSeekJump(100, 600, 10), 110), "the wheel up: +10 s");
    Check(Near(VidSeekJump(100, 600, -10), 90), "the wheel down: -10 s");
    Check(Near(VidSeekJump(4, 600, -10), 0), "back past the start: the start");
    Check(Near(VidSeekJump(595, 600, 10), 598), "on past the end: 2 s before it (not the next file)");
    Check(Near(VidSeekJump(598, 600, 10), 598), "at the room already: stays");
    Check(Near(VidSeekJump(100, 0, 10), 110), "the length not known: on by 10 s");
    Check(Near(VidSeekJump(5, 0, -10), 0), "the length not known, back past the start: the start");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
