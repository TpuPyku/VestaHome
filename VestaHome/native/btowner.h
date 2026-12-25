// btowner.h - Bluetooth for one device at a time (the user 2026-11-03: the stack keeps either the phone or the OBD
// adapter - with both it drops the phone, and each had to be paired again): who has it now, and the step to take,
// asked once a second. The owner is remembered (ini bt.owner): the OBD adapter last - it is connected again after
// a restart and the phone is let go.
#pragma once
#include <windows.h>

enum { BTO_PHONE, BTO_OBD };
// The OBD adapter at all (the user 2026-11-04, sheet 22: the phone's pairings broke again, the adapter never
// connected - "disable OBD, we do it after the release"): 0 - Bluetooth always the phone's, a stored "obd" owner
// handed back to it, no OBD rows anywhere.
// 1 again 2026-11-29 (the user: the release is out - OBD again, listening to one CAN ID).
enum { kObdOn = 1 };
// BTA_PHONE_BACK: the adapter not connected after its tries (or none chosen) - Bluetooth back to the phone, so the
// phone is not let go for ever (HU 2026-11-04). The phone's owner again (the user 2026-11-29: "the OBD connect
// breaks the phone until a reboot" - we had let the phone go and turned the stack's own connects off, and our one
// connect came while the adapter's link was still closing): BTA_PHONE_CONNECT the last phone once the adapter's link
// is fully closed and settled, again while it does not come, BTA_PHONE_GIVEUP after its tries.
// BTA_BT_RESTART (HU 2026-12-02, VestaLogs vhcan13): Bluetooth off and on once (the stack's Deinit ends every link,
// its Init connects the last phone by itself, as at a boot) - the phone's handsfree stuck "connecting" after we let it
// go (Hf_Disconnect refused it for minutes, the adapter never had its turn), or the phone not back after the adapter.
// BTA_OBD_PAIR: the adapter asks a pairing at each connect and refuses after it (its key lost; paired anew with the
// PIN it connected) - paired anew once. The same for one that refuses the link and is not among the paired devices
// (VL17 2026-12-25: chosen in the found list, never paired): paired by us, once with each PIN.
enum { BTA_NONE, BTA_PHONE_OFF, BTA_OBD_CONNECT, BTA_OBD_STOP, BTA_PHONE_BACK, BTA_PHONE_CONNECT, BTA_PHONE_GIVEUP,
       BTA_BT_RESTART, BTA_OBD_PAIR };
enum { kBtoPhoneOffMs = 10000,   // the phone back while the adapter has Bluetooth: let go again after that long
       kBtoObdWaitMs = 5000,     // the phone let go: the adapter connected after that long
       kBtoObdRetryMs = 30000,   // a connect failed: the next one after that long (since the last one began)
       kBtoObdPins = 2,          // the usual PINs (1234, 0000): an unpaired adapter paired once with each
       kBtoObdTries = 3,         // connects in a row without success, then none until asked again
       kBtoSettleMs = 3000,      // the adapter's link closed: the phone connected after that long
       kBtoPhoneRetryMs = 10000, // the phone not come: connected again after that long
       kBtoPhoneTries = 3,       // the phone's connects, then given up (the user connects it by hand)
       kBtoStuckMs = 15000 };    // the phone's handsfree "connecting" that long with no link: stuck

struct BtOwnerIn {
    int   owner;     // BTO_*
    bool  phone;     // the phone connected (handsfree, music or internet)
    bool  obdBusy;   // the adapter connecting or connected, not being stopped
    bool  obdGone;   // the adapter's thread ended: its link fully closed
    DWORD sinceObd;  // ms since that (obdGone)
    bool  letGo;     // we let the phone go (BT_CMD_PHONE "0") and it has not come back since
    bool  obdAddr;   // an adapter chosen
    bool  hold;      // a search or a pairing on its way: no connect meanwhile
    int   lastAct;   // the last step taken for this owner (BTA_*), BTA_NONE none yet
    DWORD sinceAct;  // ms since it
    int   tries;     // the owner's connects since it was set (the adapter's: since it last connected)
    DWORD hfStuckMs; // ms the phone's handsfree has been "connecting" with no link (0: not)
    bool  restarted; // Bluetooth restarted (BTA_BT_RESTART) since the owner was set
    bool  keyLost;   // the adapter asked a pairing during our connect (its key lost)
    bool  unpaired;  // the last connect refused by the adapter, which is not paired (BtObdUnpaired)
    bool  stale;     // the last connect refused by the adapter, which is among the paired ones (its key of no use?)
    int   repairs;   // pairings by us (BTA_OBD_PAIR) since the owner was set
};

// refused: the adapter was reached and refused the link; listKnown: the stack's paired list asked and come; list: n
// addresses, each `step` bytes from the last. True: not paired - that is why it refuses.
bool BtObdUnpaired(bool refused, bool listKnown, const char* list, int n, int step, const char* obdAddr);

bool BtObdListed(const char* list, int n, int step, const char* obdAddr);   // the adapter is in that list

// Our pairing of the adapter, step by step. The stack answers 129 for a device it has a key of and does nothing
// (XcbSecBondToDevice; VL17 2026-12-25: "Сопрячь" pressed twice, 129 twice): that one removed, then asked again, once.
enum { BOP_NONE, BOP_ASKED, BOP_REMOVE, BOP_AGAIN };
enum { kBtoPaired = 129 };
int BtObdPairNext(int step, bool done, int result);   // done: the step's command carried out, result: the stack's

// The phone connected (handsfree 0x11 == 2, music 0x2B >= 1, the BT modem up); the handsfree's 1 is "connecting"
bool BtPhoneLinked(int hf, int av, bool panUp);

int BtOwnerStep(const BtOwnerIn& in);   // BTA_*
// A pairing request accepted (HU 2026-11-30: the OBD adapter asks one on each connect, and giving Bluetooth to the
// phone then cut the adapter off - five times in one drive): the adapter's own (the same address, the case and the
// separators aside) keeps it the adapter's, any other device's is a phone's.
int BtOwnerForPair(const char* asked, const char* obdAddr);   // BTO_*

// The add-ons' Bluetooth services (Android Auto's) shown now ("bt.pair on=1"): a phone keeps the services it saw at
// its pairing (HU 2026-12-24). shown - one of our pairing screens is up; until - kept by the caller, 0 at first.
enum { kBtPairOfferMs = 30000 };   // after the screen too: the phone reads the list once paired
bool BtPairOffer(bool shown, DWORD now, DWORD* until);
