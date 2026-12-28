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

// The three choices sharing the phone's Bluetooth - the internet (net.mode), Bluetooth's owner, the Wi-Fi OBD adapter -
// kept whole after one of them changed (deslop 2026-12-11: was each setter calling the others in a circle): the BT
// modem or the Wi-Fi adapter chosen while the OBD adapter has Bluetooth - Bluetooth back to the phone; Bluetooth to
// the OBD adapter - its Wi-Fi twin off, the internet the Wi-Fi's. BUA_* to do.
enum { BU_NET, BU_OWNER, BU_OBDWIFI };   // what changed
enum { BUA_PHONE = 1, BUA_OBDWIFI_OFF = 2, BUA_NET_WIFI = 4 };
inline int BtUseSettle(int changed, int net, int owner, bool obdWifi)
{
    if (owner != BTO_OBD)
        return 0;
    if (changed == BU_NET)
        return net == NM_PAN ? BUA_PHONE : 0;
    if (changed == BU_OBDWIFI)
        return obdWifi ? BUA_PHONE : 0;
    return (obdWifi ? BUA_OBDWIFI_OFF : 0) | (net != NetModeForOwner(owner, net) ? BUA_NET_WIFI : 0);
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
// reboot): a refusal after one left unanswered. Refusals alone are the phone's own ("Bluetooth-модем" off). Cured:
// VestaPan.dll is on (VestaPan/native/panfix.h) - the stack cannot hang there, every refusal is the phone's.
inline bool PanStuck(bool cured, int unanswered, int refusedAfter)
{
    return !cured && unanswered > 0 && refusedAfter > 0;
}

// The settings' row when stuck, by steps (the user 2026-12-14, VL11: "the stack hung" said nothing to do): first the
// phone's "Bluetooth-modem" switch (often gone off by itself), a tap refused after that - the reboot.
enum { PSH_NONE, PSH_PHONE, PSH_REBOOT };
inline int PanStuckHint(bool stuck, int tapRefused)
{
    return !stuck ? PSH_NONE : tapRefused > 0 ? PSH_REBOOT : PSH_PHONE;
}

// The rescue (Ghidra 2026-12-03, PROJECT.md "the BT modem's hang"): the PAN flag lives in the kernel driver
// xbtprot.dll and comes back only when the link to the phone goes - so the link is dropped (the proxy's
// BT_CMD_LINKDROP: HCI Disconnect; music and calls fall for seconds - never in a call), the phone connected again and
// the BT modem asked once more. Refused at once after that - the stack is stuck (PanStuck). Once till it is online.
enum { PRS_IDLE, PRS_WAIT_CALL, PRS_DROPPED, PRS_RETRIED, PRS_USED };
enum { PRA_NONE, PRA_DROP, PRA_CONNECT, PRA_PAN, PRA_STUCK };
enum { kPanGoneMs = 5000,      // the phone gone that long: connected by us (the stack's own connect first)
       kPanNoGoneMs = 10000,   // the phone never seen gone: the BT modem asked anyway
       kPanBackMs = 60000 };   // the phone not back: given up

struct PanRescue {
    int      stage;   // PRS_*
    unsigned since;   // the stage's start, ms
    bool     gone;    // dropped: the phone seen gone
    bool     asked;   // dropped: the phone's connect asked
};

struct PanRescueIn {
    unsigned now;
    bool     unanswered;   // this second: a connect left unanswered 20 s
    bool     refused;      // this second: a connect refused
    bool     online;
    bool     call;         // a call or its sound on the phone
    bool     phone;        // the phone's handsfree connected
    bool     want;         // the BT modem still wanted (its mode, not switched off by hand)
};

inline int PanRescueTo(PanRescue* r, int stage, unsigned now, int act)
{
    PanRescue n = { stage, now, false, false };
    *r = n;
    return act;
}

inline int PanRescueAsk(PanRescue* r, bool phone, unsigned el)   // dropped, the phone not back: connected, once
{
    r->gone = r->gone || !phone;
    if (phone || r->asked || el < (unsigned)kPanGoneMs)
        return PRA_NONE;
    r->asked = true;
    return PRA_CONNECT;
}

inline int PanRescueBack(PanRescue* r, const PanRescueIn& in)   // dropped: the phone gone and back
{
    unsigned el = in.now - r->since;
    if (!in.want)
        return PanRescueTo(r, PRS_IDLE, in.now, PRA_NONE);
    if (in.phone && (r->gone || el >= (unsigned)kPanNoGoneMs))
        return PanRescueTo(r, PRS_RETRIED, in.now, PRA_PAN);
    if (el >= (unsigned)kPanBackMs)
        return PanRescueTo(r, PRS_USED, in.now, PRA_NONE);
    return PanRescueAsk(r, in.phone, el);
}

inline int PanRescueRetried(PanRescue* r, const PanRescueIn& in)   // the BT modem asked once more
{
    if (in.refused)
        return PanRescueTo(r, PRS_USED, in.now, PRA_STUCK);
    if (in.unanswered)
        return PanRescueTo(r, PRS_USED, in.now, PRA_NONE);
    return PRA_NONE;
}

inline int PanRescueWait(PanRescue* r, const PanRescueIn& in)   // left unanswered: dropped once no call
{
    if (!in.want)
        return PanRescueTo(r, PRS_IDLE, in.now, PRA_NONE);
    return in.call ? PRA_NONE : PanRescueTo(r, PRS_DROPPED, in.now, PRA_DROP);
}

// Once a second. PRA_* to do.
inline int PanRescueStep(PanRescue* r, const PanRescueIn& in)
{
    if (in.online)
        return PanRescueTo(r, PRS_IDLE, in.now, PRA_NONE);
    if (r->stage == PRS_IDLE && in.unanswered)
        PanRescueTo(r, PRS_WAIT_CALL, in.now, PRA_NONE);
    switch (r->stage) {
    case PRS_WAIT_CALL: return PanRescueWait(r, in);
    case PRS_DROPPED:   return PanRescueBack(r, in);
    case PRS_RETRIED:   return PanRescueRetried(r, in);
    }
    return PRA_NONE;
}

#endif
