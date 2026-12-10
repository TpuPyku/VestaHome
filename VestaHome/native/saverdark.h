// saverdark.h - the saver "black" (the user 2026-12-01: "режим без заставки, просто черный экран... или вообще
// отключить подсветку программно"): the saver's screen black and, a moment after it came, the backlight off (the
// stock shell's SV_BacklightOff - the GPIO of the LEDs; the touch and the MCU stay on). Lit again at once by a touch,
// a key, the rear camera, a call. Pure: the caller switches the light.
#pragma once
#include <windows.h>

enum { kSaverDarkMs = 2000 };   // the black shown that long first: the screen does not go out under a finger
// The backlight off now? The saver shown with "black" chosen for that long, no rear camera, no call
bool SaverDarkWanted(bool saverShown, bool black, bool camera, bool call, DWORD sinceSaverMs);
// The saver's idle minutes counted afresh now? Never counted yet, VestaHome just back in front (the minutes in another
// program are use), a call going on (the tester 2026-12-10: a 10 min call - the black saver at once at its end, the
// screen left dark till the knob)
bool SaverIdleRestart(bool never, bool cameFront, bool call);
