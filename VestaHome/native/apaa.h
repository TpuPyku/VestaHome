// apaa.h: the unit's access point for wireless Android Auto (the user 2026-12-10: raised at the phone's request -
// VestaAuto, the phone's AA channel over Bluetooth open, asks "wifi.ap on=1"; the phone gone, "on=0" - the access
// point down a minute later, Wi-Fi as it was). Pure, header only: VestaHome includes it, test_apaa checks it.
#ifndef APAA_H
#define APAA_H

#include <windows.h>

enum { APAA_NONE, APAA_UP, APAA_DOWN, APAA_REFUSED };
enum { kApAaOffMs = 60000 };   // the phone gone: the access point kept a minute (back soon - the same one)

struct ApAa {
    bool  held;    // the access point up for AA (not by hand)
    DWORD offAt;   // the phone gone at (| 1: never 0); 0 - there
};

// The phone's request: on - wanted, else gone. mode - "Для Android Auto" on; apUp - the access point up now.
// APAA_UP: raise it (WifiApManual(true)); APAA_REFUSED: the setting off.
static int ApAaAsk(ApAa* a, bool on, bool mode, bool apUp, DWORD now)
{
    if (!on) {
        if (a->held)
            a->offAt = now | 1;
        return APAA_NONE;
    }
    if (!mode)
        return APAA_REFUSED;
    a->offAt = 0;
    if (apUp && !a->held)
        return APAA_NONE;   // up by hand: the hand puts it down
    a->held = true;
    return APAA_UP;
}

// Once a second. APAA_DOWN: put it down (WifiApManual(false)) - the minute after the phone is over, or the setting off.
static int ApAaTick(ApAa* a, bool mode, DWORD now)
{
    if (!a->held || (mode && (!a->offAt || now - a->offAt < kApAaOffMs)))
        return APAA_NONE;
    a->held = false;
    a->offAt = 0;
    return APAA_DOWN;
}

// The add-on's own button turned off (or to the cable): no minute, down at the next tick
static void ApAaNow(ApAa* a, DWORD now)
{
    if (a->held)
        a->offAt = (now - kApAaOffMs) | 1;
}

// The BT modem while the access point is Android Auto's (the user 2026-12-28: the internet by the phone's Bluetooth
// then; the Wi-Fi's radio is the access point's). Joining the access point the air is left to it (a phone got no
// address over Wi-Fi with the BT modem up: netmode.h) - the modem let go; the session running kApAaPanMs - asked for,
// only if it was ever online here (a connect left unanswered hangs the stack), not again after a miss.
enum { APAN_NONE, APAN_OFF, APAN_ON };
enum { kApAaPanMs = 15000 };
struct ApAaPanIn {
    bool  link, panUp, known, missed;   // the session runs; the modem connecting or online; was online once; no answer
    DWORD linkMs;                       // the session's age
};
static int ApAaPan(const ApAaPanIn& in)
{
    if (!in.link)
        return in.panUp ? APAN_OFF : APAN_NONE;
    return !in.panUp && in.known && !in.missed && in.linkMs >= (DWORD)kApAaPanMs ? APAN_ON : APAN_NONE;
}

#endif
