// guardup.h - whether the guard (vh_apps.inc OnGuardTimer) may raise the started program's windows now. Not over
// VestaHome (the program stepped aside), not over the rear camera (HU 2026-10-31: OSMapsCE covered it), and not over
// another add-on's own screen (HU vhc24 2026-12-21: OSMapsCE left by its "home" button lies under everything, still
// visible - raised over BoomboxCE within half a second of opening it).
#pragma once

inline bool GuardRaises(bool homeFront, bool camera, bool guardedFront, bool addonFront)
{
    return !homeFront && !camera && (guardedFront || !addonFront);
}
