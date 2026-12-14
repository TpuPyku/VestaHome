// test_lightnight.cpp - day and night by the car's lights (lightnight.cpp), on the PC (test_lightnight.bat).
#include <stdio.h>
#include "lightnight.h"
#include "vcan3.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

int main()
{
    Check(LightNight(NB_SUN, true, true, VCL_LOW) == -1, "by the sun - no answer");
    Check(LightNight(kNightBys, true, true, VCL_LOW) == -1, "no such mode - no answer");
    Check(LightNight(NB_SIDE, false, true, VCL_SIDE) == -1, "no fresh state - no answer (the sun)");
    Check(LightNight(NB_LOW, true, false, VCL_LOW) == -1, "no lights seen - no answer");
    Check(LightNight(NB_SIDE, true, true, VCL_SIDE) == 1 && LightNight(NB_SIDE, true, true, VCL_LOW) == 1,
          "side lights: on, or the low beam - night");
    Check(LightNight(NB_SIDE, true, true, VCL_HIGH | VCL_FOGF | VCL_LEFT) == 0, "side lights: off - day");
    Check(LightNight(NB_LOW, true, true, VCL_SIDE) == 0 && LightNight(NB_LOW, true, true, VCL_LOW | VCL_SIDE) == 1,
          "low beam: the side lights alone - day; it on - night");
    printf("test_lightnight: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
