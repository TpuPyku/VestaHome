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
    Check(!PanStuck(false, 0, 0), "stuck: nothing yet");
    Check(!PanStuck(false, 1, 0), "stuck: one left unanswered, no refusal yet");
    Check(!PanStuck(false, 0, 5), "stuck: refusals alone (the phone's own) - not the stack");
    Check(PanStuck(false, 1, 1), "stuck: a refusal after one left unanswered");
    Check(!PanStuck(true, 1, 1) && !PanStuck(true, 3, 9), "stuck: never with VestaPan.dll on");
    // the hint by steps (the user 2026-12-14, VL11): first the phone's switch, a tap refused after it - the reboot
    Check(PanStuckHint(false, 0) == PSH_NONE && PanStuckHint(false, 3) == PSH_NONE, "hint: not stuck - none");
    Check(PanStuckHint(true, 0) == PSH_PHONE, "hint: stuck - first the phone's \"Bluetooth-modem\"");
    Check(PanStuckHint(true, 1) == PSH_REBOOT && PanStuckHint(true, 2) == PSH_REBOOT,
          "hint: a tap refused after it - the reboot");
}

static PanRescue Fresh()   // as VestaHome's: zero - idle
{
    PanRescue r = { PRS_IDLE };
    return r;
}

// the BT modem's rescue: a second with nothing new, the phone connected, no call, the modem wanted
static PanRescueIn Sec(unsigned now)
{
    PanRescueIn in;
    in.now = now;
    in.unanswered = in.refused = in.online = in.call = false;
    in.phone = in.want = true;
    return in;
}

static int Step(PanRescue* r, PanRescueIn in)
{
    return PanRescueStep(r, in);
}

static PanRescue Dropped()   // the link dropped at 1000 ms
{
    PanRescue r = Fresh();
    PanRescueIn in = Sec(1000);
    in.unanswered = true;
    Step(&r, in);
    return r;
}

static void RescueDrop()
{
    PanRescue r = Fresh();
    Check(Step(&r, Sec(0)) == PRA_NONE && r.stage == PRS_IDLE, "rescue: nothing happened - nothing");
    PanRescueIn in = Sec(1000);
    in.unanswered = true;
    Check(Step(&r, in) == PRA_DROP && r.stage == PRS_DROPPED, "rescue: left unanswered, no call - the link dropped");
    r = Fresh();
    in.call = true;
    Check(Step(&r, in) == PRA_NONE && r.stage == PRS_WAIT_CALL, "rescue: unanswered in a call - waits for its end");
    in = Sec(5000);
    in.call = true;
    Check(Step(&r, in) == PRA_NONE, "rescue: the call goes on - still waiting");
    Check(Step(&r, Sec(9000)) == PRA_DROP && r.stage == PRS_DROPPED && r.since == 9000,
          "rescue: the call over - the link dropped then");
    r = Fresh();
    in = Sec(1000);
    in.call = true;
    in.unanswered = true;
    Step(&r, in);
    in = Sec(2000);
    in.want = false;
    Check(Step(&r, in) == PRA_NONE && r.stage == PRS_IDLE, "rescue: waiting for a call's end, the modem not wanted - given up");
}

static void RescueBack()
{
    PanRescue r = Dropped();
    Check(Step(&r, Sec(2000)) == PRA_NONE, "rescue: the phone not seen gone yet - waits");
    Check(Step(&r, Sec(3000)) == PRA_NONE && !r.gone, "rescue: the phone still there - not taken as gone and back");
    PanRescueIn in = Sec(2500);
    in.phone = false;
    Check(Step(&r, in) == PRA_NONE && r.gone, "rescue: the phone gone");
    in.now = 1000 + kPanGoneMs - 1;
    Check(Step(&r, in) == PRA_NONE, "rescue: gone, the stack's own connect given its time");
    in.now = 1000 + kPanGoneMs;
    Check(Step(&r, in) == PRA_CONNECT, "rescue: gone 5 s - the phone connected");
    in.now += 1000;
    Check(Step(&r, in) == PRA_NONE, "rescue: the connect asked once");
    Check(Step(&r, Sec(9000)) == PRA_PAN && r.stage == PRS_RETRIED, "rescue: the phone back - the BT modem once more");

    r = Dropped();
    Check(Step(&r, Sec(1000 + kPanNoGoneMs - 1)) == PRA_NONE, "rescue: never seen gone - waits a while");
    Check(Step(&r, Sec(1000 + kPanNoGoneMs)) == PRA_PAN, "rescue: never seen gone - the BT modem once more anyway");

    r = Dropped();
    in = Sec(1000 + kPanBackMs);
    in.phone = false;
    Check(Step(&r, in) == PRA_NONE && r.stage == PRS_USED, "rescue: the phone not back in a minute - given up");
    r = Dropped();
    in = Sec(3000);
    in.want = false;
    Check(Step(&r, in) == PRA_NONE && r.stage == PRS_IDLE, "rescue: dropped, the modem no longer wanted - no retry");
}

static void RescueEnd()
{
    PanRescue r = Dropped();
    Step(&r, Sec(1000 + kPanNoGoneMs));   // retried
    PanRescueIn in = Sec(20000);
    in.refused = true;
    Check(Step(&r, in) == PRA_STUCK && r.stage == PRS_USED, "rescue: the retry refused at once - the stack is stuck");
    in = Sec(30000);
    in.unanswered = true;
    Check(Step(&r, in) == PRA_NONE && r.stage == PRS_USED, "rescue: used - no second drop");
    in = Sec(31000);
    in.online = true;
    Check(Step(&r, in) == PRA_NONE && r.stage == PRS_IDLE, "rescue: online - ready for the next time");

    r = Dropped();
    Step(&r, Sec(1000 + kPanNoGoneMs));
    in = Sec(40000);
    in.unanswered = true;
    Check(Step(&r, in) == PRA_NONE && r.stage == PRS_USED, "rescue: the retry unanswered too - no more drops");
    r = Dropped();
    in = Sec(1500);
    in.refused = true;
    in.phone = false;
    Check(Step(&r, in) == PRA_NONE && r.stage == PRS_DROPPED, "rescue: a refusal from the drop itself - not counted");
    r = Dropped();
    Step(&r, Sec(1000 + kPanNoGoneMs));
    Check(Step(&r, Sec(25000)) == PRA_NONE && r.stage == PRS_RETRIED, "rescue: the retry under way - waits");
}

// The three choices sharing the phone's Bluetooth kept whole after one changed (BtUseSettle)
static void BtUse()
{
    Check(BtUseSettle(BU_NET, NM_PAN, BTO_OBD, false) == BUA_PHONE, "use: the BT modem chosen, OBD had it - the phone");
    Check(BtUseSettle(BU_NET, NM_PAN, BTO_PHONE, false) == 0, "use: the BT modem chosen, the phone has it - nothing");
    Check(BtUseSettle(BU_NET, NM_WIFI, BTO_OBD, false) == 0, "use: the Wi-Fi chosen - the adapter keeps it");
    Check(BtUseSettle(BU_NET, NM_WIFI, BTO_OBD, true) == 0, "use: the Wi-Fi chosen - not the OBD Wi-Fi's business");
    Check(BtUseSettle(BU_OBDWIFI, NM_WIFI, BTO_OBD, true) == BUA_PHONE, "use: the Wi-Fi adapter on - the phone");
    Check(BtUseSettle(BU_OBDWIFI, NM_WIFI, BTO_OBD, false) == 0, "use: the Wi-Fi adapter off - nothing");
    Check(BtUseSettle(BU_OBDWIFI, NM_WIFI, BTO_PHONE, true) == 0, "use: the Wi-Fi adapter on, the phone has it");
    Check(BtUseSettle(BU_OBDWIFI, NM_PAN, BTO_OBD, false) == 0, "use: the OBD Wi-Fi off - not the modem's business");
    Check(BtUseSettle(BU_OWNER, NM_PAN, BTO_OBD, true) == (BUA_OBDWIFI_OFF | BUA_NET_WIFI),
          "use: to the adapter - its Wi-Fi twin off, the internet the Wi-Fi's");
    Check(BtUseSettle(BU_OWNER, NM_WIFI, BTO_OBD, true) == BUA_OBDWIFI_OFF, "use: to the adapter, the Wi-Fi already");
    Check(BtUseSettle(BU_OWNER, NM_PAN, BTO_OBD, false) == BUA_NET_WIFI, "use: to the adapter, no Wi-Fi twin");
    Check(BtUseSettle(BU_OWNER, NM_WIFI, BTO_OBD, false) == 0, "use: to the adapter, all whole");
    Check(BtUseSettle(BU_OWNER, NM_PAN, BTO_PHONE, true) == 0, "use: to the phone - nothing else changes");
}

int main()
{
    Pair();
    PanModeSteps();
    WifiModeSteps();
    PanAllowed();
    Stuck();
    RescueDrop();
    RescueBack();
    RescueEnd();
    BtUse();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
