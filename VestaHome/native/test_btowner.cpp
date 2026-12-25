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
    in.hfStuckMs = 0;
    in.restarted = false;
    in.keyLost = false;
    in.unpaired = false;
    in.repairs = 0;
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
    Check(BtOwnerStep(in) == BTA_BT_RESTART, "back: tries used up - Bluetooth restarted once (the stack's own connect)");
    in.restarted = true;
    Check(BtOwnerStep(in) == BTA_PHONE_GIVEUP, "back: tries used up after the restart - given up");
    in.phone = true;
    Check(BtOwnerStep(in) == BTA_NONE, "back: tries used up but the phone came - nothing");
}

// HU 2026-12-02 (VestaLogs vhcan13, boots 5, 8): the handsfree's "connecting" (1) taken for a phone - the adapter never
// tried while the phone was let go every 10 s, and "the phone came back" ended the phone's connects too early
static void PhoneLinked()
{
    Check(!BtPhoneLinked(1, 0, false), "linked: handsfree connecting only - not a phone");
    Check(!BtPhoneLinked(0, 0, false), "linked: nothing - not a phone");
    Check(BtPhoneLinked(2, 0, false), "linked: handsfree connected");
    Check(BtPhoneLinked(0, 1, false), "linked: music connected");
    Check(BtPhoneLinked(1, 2, false), "linked: music playing");
    Check(BtPhoneLinked(-1, -1, true), "linked: the BT modem up");
    Check(!BtPhoneLinked(-1, -1, false), "linked: nothing known yet - not a phone");
}

// the phone's handsfree stuck "connecting" after we let it go (HU 2026-12-02, boot 5: Hf_Disconnect refused for 3 min):
// Bluetooth off and on once (Deinit ends every link), the adapter not connected meanwhile
static void ObdPhoneStuck()
{
    BtOwnerIn in = Obd();
    in.lastAct = BTA_PHONE_OFF;
    in.sinceAct = kBtoObdWaitMs;
    in.hfStuckMs = kBtoStuckMs - 1;
    Check(BtOwnerStep(in) == BTA_NONE, "stuck: the handsfree connecting - the adapter waits");
    in.hfStuckMs = kBtoStuckMs;
    Check(BtOwnerStep(in) == BTA_BT_RESTART, "stuck: connecting that long - Bluetooth restarted");
    in.hold = true;
    Check(BtOwnerStep(in) == BTA_NONE, "stuck: a search on its way - no restart");
    in.hold = false;
    in.obdGone = false;
    Check(BtOwnerStep(in) == BTA_NONE, "stuck: the adapter's link closing - no restart");
    in.obdGone = true;
    in.restarted = true;
    Check(BtOwnerStep(in) == BTA_OBD_CONNECT, "stuck: restarted once already - the adapter all the same");
    Check(kBtoStuckMs == 15000 && kBtoPhoneTries == 3, "stuck: 15 s connecting; the phone's 3 tries");
}

// the adapter asks a pairing at each connect and refuses after it (HU 2026-12-02, boots 5-6: its key lost; boot 7 -
// paired anew with the PIN, connected): paired anew once, then connected
static void ObdKeyLost()
{
    BtOwnerIn in = Obd();
    in.lastAct = BTA_OBD_CONNECT;
    in.tries = 1;
    in.keyLost = true;
    Check(BtOwnerStep(in) == BTA_OBD_PAIR, "key: the adapter asked a pairing and failed - paired anew");
    in.obdBusy = true;
    Check(BtOwnerStep(in) == BTA_NONE, "key: the adapter still connecting - no pairing");
    in.obdBusy = false;
    in.hold = true;
    Check(BtOwnerStep(in) == BTA_NONE, "key: a pairing on its way - waited");
    in.hold = false;
    in.repairs = 1;
    in.sinceAct = kBtoObdRetryMs;
    Check(BtOwnerStep(in) == BTA_OBD_CONNECT, "key: paired anew once already - connected");
    in.lastAct = BTA_OBD_PAIR;
    in.sinceAct = kBtoObdWaitMs - 1;
    Check(BtOwnerStep(in) == BTA_NONE, "key: just paired - waited");
    in.sinceAct = kBtoObdWaitMs;
    Check(BtOwnerStep(in) == BTA_OBD_CONNECT, "key: paired - connected");
}

// the adapter refuses and is not among the paired ones (VL17 2026-12-25: chosen in the list, never paired - the link
// refused three times, Bluetooth back to the phone): paired by ourselves, once with each PIN
static void ObdUnpaired()
{
    BtOwnerIn in = Obd();
    in.lastAct = BTA_OBD_CONNECT;
    in.tries = 1;
    in.unpaired = true;
    Check(BtOwnerStep(in) == BTA_OBD_PAIR, "unpaired: refused - paired");
    in.obdBusy = true;
    Check(BtOwnerStep(in) == BTA_NONE, "unpaired: still connecting - no pairing");
    in.obdBusy = false;
    in.hold = true;
    Check(BtOwnerStep(in) == BTA_NONE, "unpaired: a pairing on its way - waited");
    in.hold = false;
    in.lastAct = BTA_OBD_PAIR;
    in.repairs = 1;
    in.sinceAct = kBtoObdWaitMs;
    Check(BtOwnerStep(in) == BTA_OBD_CONNECT, "unpaired: after the pairing - connected");
    in.lastAct = BTA_OBD_CONNECT;
    in.tries = 2;
    Check(BtOwnerStep(in) == BTA_OBD_PAIR, "unpaired: refused again - the other PIN");
    in.repairs = kBtoObdPins;
    in.sinceAct = kBtoObdRetryMs;
    Check(BtOwnerStep(in) == BTA_OBD_CONNECT, "unpaired: both PINs tried - the last connect");
    in.tries = kBtoObdTries;
    Check(BtOwnerStep(in) == BTA_PHONE_BACK, "unpaired: tries used up - back to the phone");
}

static void ObdUnpairedList()   // refused and not in the stack's list, the list being known
{
    static const char list[2][18] = { "11:22:33:44:55:66", "00:1d:a5:04:99:4b" };
    Check(!BtObdUnpaired(false, true, list[0], 2, 18, "00:00:00:00:00:01"), "list: not refused - nothing");
    Check(!BtObdUnpaired(true, false, list[0], 0, 18, "00:00:00:00:00:01"), "list: not asked yet - nothing");
    Check(!BtObdUnpaired(true, true, list[0], 2, 18, "00:1D:A5:04:99:4B"), "list: there (the case aside) - paired");
    Check(BtObdUnpaired(true, true, list[0], 1, 18, "00:1D:A5:04:99:4B"), "list: only the first one looked at - not there");
    Check(BtObdUnpaired(true, true, list[0], 0, 18, "00:1D:A5:04:99:4B"), "list: empty - not paired");
}

// among the paired ones and still refuses (VL17 2026-12-25: "Сопрячь" answered 129 - paired already, nothing done): its
// kept key is of no use - paired anew, once, after the second refusal
static void ObdStale()
{
    static const char list[2][18] = { "11:22:33:44:55:66", "00:1d:a5:04:99:4b" };
    Check(BtObdListed(list[0], 2, 18, "00:1D:A5:04:99:4B"), "listed: there, the case aside");
    Check(!BtObdListed(list[0], 1, 18, "00:1D:A5:04:99:4B"), "listed: only the first one looked at");
    BtOwnerIn in = Obd();
    in.lastAct = BTA_OBD_CONNECT;
    in.stale = true;
    in.tries = 1;
    in.sinceAct = kBtoObdRetryMs;
    Check(BtOwnerStep(in) == BTA_OBD_CONNECT, "stale: the first refusal - connected again");
    in.tries = 2;
    Check(BtOwnerStep(in) == BTA_OBD_PAIR, "stale: the second refusal - paired anew");
    in.repairs = 1;
    Check(BtOwnerStep(in) == BTA_OBD_CONNECT, "stale: once only");
}

static void ObdPairSteps()   // the pairing of one the stack holds for paired: removed, then paired
{
    Check(BtObdPairNext(BOP_ASKED, false, 0) == BOP_ASKED, "pair: not carried out yet - waited");
    Check(BtObdPairNext(BOP_ASKED, true, 2) == BOP_NONE, "pair: started - nothing more");
    Check(BtObdPairNext(BOP_ASKED, true, kBtoPaired) == BOP_REMOVE, "pair: paired already - removed");
    Check(BtObdPairNext(BOP_REMOVE, false, kBtoPaired) == BOP_REMOVE, "pair: the removal waited for");
    Check(BtObdPairNext(BOP_REMOVE, true, 0) == BOP_AGAIN, "pair: removed - asked again");
    Check(BtObdPairNext(BOP_AGAIN, true, kBtoPaired) == BOP_NONE, "pair: paired already again - no loop");
    Check(BtObdPairNext(BOP_NONE, true, kBtoPaired) == BOP_NONE, "pair: none of ours");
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

// The add-ons' Bluetooth services shown to a phone being paired (it keeps the list it saw then), 30 s after our
// pairing screens too: it reads the list once the pairing is over
static void PairServices()
{
    DWORD until = 0;
    Check(!BtPairOffer(false, 1000, &until), "services: no pairing - not shown");
    Check(BtPairOffer(true, 2000, &until), "services: a pairing screen - shown");
    Check(BtPairOffer(false, 2000 + kBtPairOfferMs - 1, &until), "services: the screen just left - still shown");
    Check(!BtPairOffer(false, 2001 + kBtPairOfferMs, &until), "services: long left - not shown");
    Check(!BtPairOffer(false, 0x90000000u, &until), "services: over for good (the tick far on)");
    Check(BtPairOffer(true, 0xFFFFFF00u, &until) && BtPairOffer(false, 100, &until), "services: the tick wraps");
}

int main()
{
    PairServices();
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
    PhoneLinked();
    ObdPhoneStuck();
    ObdKeyLost();
    ObdUnpaired();
    ObdUnpairedList();
    ObdStale();
    ObdPairSteps();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
