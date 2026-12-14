// lightnight.h - day and night by the car's lights (the user 2026-12-14, item 8: as the CAN panel 1.3.6's NightMode -
// 1 by the side lights, 2 by the low beam), from the CAN module's state (VestaCore vcan3: VCL_*); "Авто по солнцу"
// stays the default. No fresh CAN state with the lights - no answer: by the sun. Pure.
#pragma once

enum { NB_SUN, NB_SIDE, NB_LOW, kNightBys };

// by NB_*; fresh: the state recent; hasLight, light: its lights (VCL_*). -1 no answer (the sun's), 0 day, 1 night
int LightNight(int by, bool fresh, bool hasLight, int light);
