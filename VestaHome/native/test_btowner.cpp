// test_btowner.cpp - Bluetooth for one device at a time (btowner.cpp) on the PC (test_btowner.bat).
#include <windows.h>
#include <stdio.h>
#include "btowner.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

// the adapter's owner, an adapter chosen, nothing done yet
static BtOwnerIn Obd()
{
    BtOwnerIn in;
    in.owner = BTO_OBD;
    in.phone = false;
    in.obdBusy = false;
    in.obdGone = true;
    in.sinceObd = 600000;
    in.letGo = false;
    in.obdAddr = true;
    in.hold = false;
    in.lastAct = BTA_NONE;
    in.sinceAct = 0;
    in.tries = 0;
    return in;
}

static void PhoneOwner()
{
    BtOwnerIn in = Obd();
    in.owner = BTO_PHONE;
    Check(BtOwnerStep(in) == BTA_NONE, "phone: the adapter idle - nothing");
    in.obdBusy = true;
    Check(BtOwnerStep(in) == BTA_OBD_STOP, "phone: the adapter busy - stopped");
    in.phone = true;
    Check(BtOwnerStep(in) == BTA_OBD_STOP, "phone connected, the adapter busy - stopped");
    in.letGo = true;
    in.phone = false;
    Check(BtOwnerStep(in) == BTA_OBD_STOP, "phone let go, the adapter busy - stopped first");
}

// Bluetooth back to the phone after the adapter (the user 2026-11-29: the phone not back until a reboot): we had let
// it go, so it is connected by us - once the adapter's link is closed and settled, again while it does not come
static BtOwnerIn PhoneBack()
{
    BtOwnerIn in = Obd();
    in.owner = BTO_PHONE;
    in.letGo = true;
    in.sinceObd = kBtoSettleMs;
    return in;
}

static void PhoneBackWaits()
{
    BtOwnerIn in = PhoneBack();
    in.obdGone = false;
    Check(BtOwnerStep(in) == BTA_NONE, "back: the adapter's link still closing - waited");
    in.obdGone = true;
    in.sinceObd = kBtoSettleMs - 1;
    Check(BtOwnerStep(in) == BTA_NONE, "back: the link just closed - settled first");
    in.sinceObd = kBtoSettleMs;
    Check(BtOwnerStep(in) == BTA_PHONE_CONNECT, "back: the link closed and settled - the phone connected");
    in.hold = true;
    Check(BtOwnerStep(in) == BTA_NONE, "back: a search or a pairing on its way - no connect");
}

static void PhoneBackNotNeeded()
{
    BtOwnerIn in = PhoneBack();
    in.letGo = false;
    Check(BtOwnerStep(in) == BTA_NONE, "back: the phone never let go by us - the stack's own connects");
    in.letGo = true;
    in.phone = true;
    Check(BtOwnerStep(in) == BTA_NONE, "back: the phone came - nothing");
}

static void PhoneBackRetry()
{
    BtOwnerIn in = PhoneBack();
    in.lastAct = BTA_PHONE_CONNECT;
    in.tries = 1;
    in.sinceAct = kBtoPhoneRetryMs - 1;
    Check(BtOwnerStep(in) == BTA_NONE, "back: connected just now - waited");
    in.sinceAct = kBtoPhoneRetryMs;
    Check(BtOwnerStep(in) == BTA_PHONE_CONNECT, "back: the phone not come - connected again");
    in.tries = kBtoPhoneTries - 1;
    Check(BtOwnerStep(in) == BTA_PHONE_CONNECT, "back: the last try");
    in.tries = kBtoPhoneTries;
    in.sinceAct = kBtoPhoneRetryMs - 1;
    Check(BtOwnerStep(in) == BTA_NONE, "back: the last try - its time waited");
    in.sinceAct = kBtoPhoneRetryMs;
    Check(BtOwnerStep(in) == BTA_PHONE_GIVEUP, "back: tries used up - given up");
    in.phone = true;
    Check(BtOwnerStep(in) == BTA_NONE, "back: tries used up but the phone came - nothing");
}

// the adapter being stopped (its thread closing the port, up to 5 s): not stopped again, not connected meanwhile
static void ObdClosing()
{
    BtOwnerIn in = Obd();
    in.obdGone = false;
    in.lastAct = BTA_PHONE_OFF;
    in.sinceAct = kBtoObdWaitMs;
    Check(BtOwnerStep(in) == BTA_NONE, "obd: the old link still closing - no connect");
    in.tries = kBtoObdTries;
    Check(BtOwnerStep(in) == BTA_NONE, "obd: tries used up, the link closing - not given back yet");
    in.obdGone = true;
    Check(BtOwnerStep(in) == BTA_PHONE_BACK, "obd: tries used up, the link closed - back to the phone");
}

static void ObdStart()
{
    BtOwnerIn in = Obd();
    Check(BtOwnerStep(in) == BTA_PHONE_OFF, "obd: the first step lets the phone go (the stack's connects off)");
    in.phone = true;
    Check(BtOwnerStep(in) == BTA_PHONE_OFF, "obd: the first step with the phone connected");
    in.hold = true;
    Check(BtOwnerStep(in) == BTA_PHONE_OFF, "obd: the phone let go during a search too");
}

static void ObdPhoneBack()
{
    BtOwnerIn in = Obd();
    in.phone = true;
    in.lastAct = BTA_PHONE_OFF;
    in.sinceAct = kBtoPhoneOffMs - 1;
    Check(BtOwnerStep(in) == BTA_NONE, "obd: the phone still there just after - waited");
    in.sinceAct = kBtoPhoneOffMs;
    Check(BtOwnerStep(in) == BTA_PHONE_OFF, "obd: the phone still there - let go again");
    in.lastAct = BTA_OBD_CONNECT;
    in.obdBusy = true;
    Check(BtOwnerStep(in) == BTA_PHONE_OFF, "obd: the phone came back while the adapter is on");
}

static void ObdConnect()
{
    BtOwnerIn in = Obd();
    in.lastAct = BTA_PHONE_OFF;
    in.sinceAct = kBtoObdWaitMs - 1;
    Check(BtOwnerStep(in) == BTA_NONE, "obd: the phone just let go - waited");
    in.sinceAct = kBtoObdWaitMs;
    Check(BtOwnerStep(in) == BTA_OBD_CONNECT, "obd: the phone gone - the adapter connected");
    in.hold = true;
    Check(BtOwnerStep(in) == BTA_NONE, "obd: a search on its way - no connect");
    in.hold = false;
    in.obdAddr = false;
    Check(BtOwnerStep(in) == BTA_PHONE_BACK, "obd: no adapter chosen - no connect, back to the phone");
    in.obdAddr = true;
    in.obdBusy = true;
    Check(BtOwnerStep(in) == BTA_NONE, "obd: the adapter busy - nothing");
}

static void ObdRetry()
{
    BtOwnerIn in = Obd();
    in.lastAct = BTA_OBD_CONNECT;
    in.tries = 1;
    in.sinceAct = kBtoObdRetryMs - 1;
    Check(BtOwnerStep(in) == BTA_NONE, "obd: a connect failed just now - waited");
    in.sinceAct = kBtoObdRetryMs;
    Check(BtOwnerStep(in) == BTA_OBD_CONNECT, "obd: a connect failed - again");
    in.tries = kBtoObdTries - 1;
    Check(BtOwnerStep(in) == BTA_OBD_CONNECT, "obd: the last try");
    in.tries = kBtoObdTries;
    Check(BtOwnerStep(in) == BTA_PHONE_BACK, "obd: tries used up - Bluetooth back to the phone");
    in.phone = true;
    Check(BtOwnerStep(in) == BTA_PHONE_BACK, "obd: tries used up, the phone there - back to it, not let go");
    in.obdBusy = true;
    Check(BtOwnerStep(in) == BTA_PHONE_OFF, "obd: tries used up but the adapter connecting - the phone let go");
    in.obdBusy = false;
    in.hold = true;
    Check(BtOwnerStep(in) == BTA_PHONE_OFF, "obd: tries used up, a search on its way - not given back");
}

// HU 2026-11-04: the adapter never connected and the phone was let go every 10 s until both were paired again
static void ObdNoAdapter()
{
    BtOwnerIn in = Obd();
    in.obdAddr = false;
    in.lastAct = BTA_PHONE_OFF;
    in.sinceAct = kBtoPhoneOffMs;
    Check(BtOwnerStep(in) == BTA_PHONE_BACK, "obd: no adapter chosen - back to the phone");
    in.hold = true;
    Check(BtOwnerStep(in) == BTA_NONE, "obd: no adapter yet, a search on its way - waited");
}

// HU 2026-11-30: the adapter's pairing request accepted gave Bluetooth to the phone - the adapter cut off each time
static void PairOwner()
{
    Check(BtOwnerForPair("AA:BB:CC:DD:EE:0F", "AA:BB:CC:DD:EE:0F") == BTO_OBD, "pair: the adapter's - stays the adapter's");
    Check(BtOwnerForPair("aa-bb-cc-dd-ee-0f", "AA:BB:CC:DD:EE:0F") == BTO_OBD, "pair: the adapter's, other case and separators");
    Check(BtOwnerForPair("AA:BB:CC:DD:EE:10", "AA:BB:CC:DD:EE:0F") == BTO_PHONE, "pair: another device - the phone's");
    Check(BtOwnerForPair("AA:BB:CC:DD:EE:0", "AA:BB:CC:DD:EE:0F") == BTO_PHONE, "pair: a shorter address - not the adapter");
    Check(BtOwnerForPair("AA:BB:CC:DD:EE:0F", "") == BTO_PHONE, "pair: no adapter chosen - the phone's");
    Check(BtOwnerForPair("", "") == BTO_PHONE, "pair: no address at all - the phone's");
}

int main()
{
    PairOwner();
    PhoneOwner();
    PhoneBackWaits();
    PhoneBackNotNeeded();
    PhoneBackRetry();
    ObdClosing();
    ObdStart();
    ObdPhoneBack();
    ObdConnect();
    ObdRetry();
    ObdNoAdapter();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
