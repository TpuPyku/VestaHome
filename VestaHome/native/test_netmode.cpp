// test_netmode.cpp - netmode.h on the PC (test_netmode.bat): one internet over the air, the pair's rules with
// Bluetooth's owner, the switch's steps, the BT modem's stuck stack.
#include <windows.h>
#include <stdio.h>
#include "netmode.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

// the BT modem's mode, the Wi-Fi's switch off, the modem idle, just switched
static NetModeIn Pan()
{
    NetModeIn in;
    in.mode = NM_PAN;
    in.wifiOn = false;
    in.wifiBack = false;
    in.panUp = false;
    in.panAsked = false;
    in.sinceSwitch = 0;
    return in;
}

static void Pair()
{
    Check(NetModeForOwner(BTO_OBD, NM_PAN) == NM_WIFI, "pair: the adapter's Bluetooth - the BT modem impossible, the Wi-Fi");
    Check(NetModeForOwner(BTO_OBD, NM_WIFI) == NM_WIFI, "pair: the adapter's Bluetooth, the Wi-Fi - kept");
    Check(NetModeForOwner(BTO_PHONE, NM_PAN) == NM_PAN, "pair: the phone's Bluetooth, the BT modem - kept");
    Check(NetModeForOwner(BTO_PHONE, NM_WIFI) == NM_WIFI, "pair: the phone's Bluetooth, the Wi-Fi - kept");
    Check(OwnerForNetMode(NM_PAN, BTO_OBD) == BTO_PHONE, "pair: the BT modem chosen - Bluetooth to the phone");
    Check(OwnerForNetMode(NM_PAN, BTO_PHONE) == BTO_PHONE, "pair: the BT modem, the phone's - kept");
    Check(OwnerForNetMode(NM_WIFI, BTO_OBD) == BTO_OBD, "pair: the Wi-Fi chosen - the adapter keeps Bluetooth");
}

static void PanModeSteps()
{
    NetModeIn in = Pan();
    Check(NetModeStep(in) == 0, "pan: the Wi-Fi off already - nothing");
    in.wifiOn = true;
    Check(NetModeStep(in) == NMA_WIFI_OFF, "pan: the Wi-Fi on - its radio off");
    in.wifiOn = false;
    in.panUp = true;
    Check(NetModeStep(in) == 0, "pan: the modem up - left alone");
    in.wifiBack = true;   // (a stale flag of the other mode)
    Check(NetModeStep(in) == 0, "pan: no Wi-Fi back in the modem's mode");
}

static void WifiModeSteps()
{
    NetModeIn in = Pan();
    in.mode = NM_WIFI;
    in.wifiBack = true;
    in.panUp = true;
    Check(NetModeStep(in) == NMA_PAN_OFF, "wifi: the modem up - let go first, the Wi-Fi waits");
    in.panAsked = true;
    in.sinceSwitch = kNetSettleMs - 1;
    Check(NetModeStep(in) == 0, "wifi: the modem's off asked, not ended - waited");
    in.sinceSwitch = kNetSettleMs;
    Check(NetModeStep(in) == NMA_WIFI_ON, "wifi: the modem not ended in time - the Wi-Fi on all the same");
    in.panUp = false;
    in.sinceSwitch = 0;
    Check(NetModeStep(in) == NMA_WIFI_ON, "wifi: the modem down - the Wi-Fi on at once");
    in.wifiOn = true;
    Check(NetModeStep(in) == 0, "wifi: the Wi-Fi on already - nothing");
    in.wifiOn = false;
    in.wifiBack = false;
    Check(NetModeStep(in) == 0, "wifi: switched off by hand - left off");
    in.panUp = true;
    in.panAsked = false;
    Check(NetModeStep(in) == NMA_PAN_OFF, "wifi: a modem up in the Wi-Fi's mode - let go");
    in.wifiBack = true;
    in.sinceSwitch = kNetSettleMs;
    Check(NetModeStep(in) == (NMA_PAN_OFF | NMA_WIFI_ON), "wifi: the modem up that long - let go and the Wi-Fi on");
    Check(NMA_PAN_OFF && NMA_WIFI_OFF && NMA_WIFI_ON && !(NMA_PAN_OFF & NMA_WIFI_OFF) &&
          !(NMA_PAN_OFF & NMA_WIFI_ON) && !(NMA_WIFI_OFF & NMA_WIFI_ON), "wifi: the steps are bits of their own");
    Check(kNetSettleMs == 5000, "wifi: 5 s for the modem's end");
}

static void PanAllowed()
{
    Check(PanModeAllows(NM_PAN, BTO_PHONE, WIFI_OFF, false), "allow: its mode, the phone's, the radio off");
    Check(PanModeAllows(NM_PAN, BTO_PHONE, WIFI_NOADAPTER, false), "allow: no Wi-Fi adapter - as off");
    Check(PanModeAllows(NM_PAN, BTO_PHONE, WIFI_NOWZC, false), "allow: no WZC - as off");
    Check(!PanModeAllows(NM_PAN, BTO_PHONE, WIFI_DISCONNECTED, false), "allow: the radio still going off - waits");
    Check(!PanModeAllows(NM_PAN, BTO_PHONE, WIFI_AP, false), "allow: the unit's access point on - waits");
    Check(PanModeAllows(NM_PAN, BTO_PHONE, WIFI_CONNECTED, true), "allow: the Wi-Fi hung - the modem is all that is left");
    Check(!PanModeAllows(NM_WIFI, BTO_PHONE, WIFI_OFF, false), "allow: the Wi-Fi's mode - never by itself");
    Check(!PanModeAllows(NM_PAN, BTO_OBD, WIFI_OFF, false), "allow: the adapter's Bluetooth - no modem");
}

static void Stuck()
{
    Check(!PanStuck(0, 0), "stuck: nothing yet");
    Check(!PanStuck(1, 0), "stuck: one left unanswered, no refusal yet");
    Check(!PanStuck(0, 5), "stuck: refusals alone (the phone's own) - not the stack");
    Check(PanStuck(1, 1), "stuck: a refusal after one left unanswered");
}

int main()
{
    Pair();
    PanModeSteps();
    WifiModeSteps();
    PanAllowed();
    Stuck();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
