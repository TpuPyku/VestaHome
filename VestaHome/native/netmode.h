// netmode.h - one internet over the air: the Wi-Fi or the BT modem (the phone's internet over Bluetooth PAN), chosen
// in Settings -> Network (ini net.mode; the user 2026-12-03: "Wi-Fi does not connect after the BT modem, the BT modem
// not after the Wi-Fi - a reboot needed; clear switches"). The two share the 2.4 GHz air and nothing in the firmware
// coordinates them (PROJECT.md "Wi-Fi и BT мешают друг другу"): with the BT modem up the Wi-Fi got no address (0 of 24
// joins), a BT modem's connect left unanswered hung WZC until a reboot (9 of 9 stalls) and the modem itself (0 of 27
// boots back). So: the Wi-Fi's mode - the BT modem never started; the BT modem's - the Wi-Fi's radio off first.
// Bluetooth's owner (btowner.h) goes with it: the BT modem is the phone's, the OBD adapter's Bluetooth leaves the Wi-Fi.
#ifndef NETMODE_H
#define NETMODE_H

#include "wifi.h"
#include "btowner.h"

enum { NM_WIFI, NM_PAN };   // ini net.mode: wifi / pan

// The pair (internet, Bluetooth) made whole after one of them changed: the adapter's Bluetooth - the Wi-Fi
inline int NetModeForOwner(int owner, int net)
{
    return owner == BTO_OBD ? NM_WIFI : net;
}

// ... the BT modem chosen - Bluetooth to the phone
inline int OwnerForNetMode(int net, int owner)
{
    return net == NM_PAN ? BTO_PHONE : owner;
}

enum { NMA_PAN_OFF = 1,    // the BT modem let go (once: panAsked)
       NMA_WIFI_OFF = 2,   // the Wi-Fi's radio off (its switch with it)
       NMA_WIFI_ON = 4 };  // the Wi-Fi's radio on (the mode turned to it)
enum { kNetSettleMs = 5000 };   // the BT modem's off asked: the Wi-Fi on after its end, or that long

struct NetModeIn {
    int      mode;         // NM_*
    bool     wifiOn;       // the Wi-Fi's switch
    bool     wifiBack;     // the mode turned to the Wi-Fi: its radio to come on
    bool     panUp;        // the BT modem connecting or online
    bool     panAsked;     // its off asked since the mode turned
    unsigned sinceSwitch;  // ms since the mode turned
};

// Once a second: the other one let go. NMA_* to do.
inline int NetModeStep(const NetModeIn& in)
{
    if (in.mode == NM_PAN)
        return in.wifiOn ? NMA_WIFI_OFF : 0;
    int act = in.panUp && !in.panAsked ? NMA_PAN_OFF : 0;
    if (in.wifiBack && !in.wifiOn && (!in.panUp || in.sinceSwitch >= (unsigned)kNetSettleMs))
        act |= NMA_WIFI_ON;
    return act;
}

// The BT modem started by itself: only in its mode, with the phone's Bluetooth and the Wi-Fi's radio really off (or
// the Wi-Fi hung: the modem is all that is left)
inline bool PanModeAllows(int mode, int owner, int wifiState, bool wifiHung)
{
    return mode == NM_PAN && owner == BTO_PHONE && (wifiState <= WIFI_OFF || wifiHung);
}

// The BT modem's stack stuck (the HU logs 2026-11-05..12-02, 51 boots: after a connect left unanswered 20 s the modem
// came back in 0 of 27, 200 later connects refused at once, Bluetooth off / on in 6 of them did not help - only a
// reboot): a refusal after one left unanswered. Refusals alone are the phone's own ("Bluetooth-модем" off).
inline bool PanStuck(int unanswered, int refusedAfter)
{
    return unanswered > 0 && refusedAfter > 0;
}

#endif
