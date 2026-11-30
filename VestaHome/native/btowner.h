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
enum { BTA_NONE, BTA_PHONE_OFF, BTA_OBD_CONNECT, BTA_OBD_STOP, BTA_PHONE_BACK, BTA_PHONE_CONNECT, BTA_PHONE_GIVEUP };
enum { kBtoPhoneOffMs = 10000,   // the phone back while the adapter has Bluetooth: let go again after that long
       kBtoObdWaitMs = 5000,     // the phone let go: the adapter connected after that long
       kBtoObdRetryMs = 30000,   // a connect failed: the next one after that long (since the last one began)
       kBtoObdTries = 3,         // connects in a row without success, then none until asked again
       kBtoSettleMs = 3000,      // the adapter's link closed: the phone connected after that long
       kBtoPhoneRetryMs = 10000, // the phone not come: connected again after that long
       kBtoPhoneTries = 3 };     // the phone's connects, then given up (the user connects it by hand)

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
};

int BtOwnerStep(const BtOwnerIn& in);   // BTA_*
// A pairing request accepted (HU 2026-11-30: the OBD adapter asks one on each connect, and giving Bluetooth to the
// phone then cut the adapter off - five times in one drive): the adapter's own (the same address, the case and the
// separators aside) keeps it the adapter's, any other device's is a phone's.
int BtOwnerForPair(const char* asked, const char* obdAddr);   // BTO_*
