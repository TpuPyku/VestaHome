// lightnight.cpp - day and night by the car's lights (lightnight.h)
#include "lightnight.h"
#include "vcan3.h"

int LightNight(int by, bool fresh, bool hasLight, int light)
{
    if (by == NB_SUN || by >= kNightBys || !fresh || !hasLight)
        return -1;
    int want = by == NB_SIDE ? VCL_SIDE | VCL_LOW : VCL_LOW;   // (the low beam: the side lights on too)
    return (light & want) != 0;
}
