// btowner.cpp - Bluetooth for one device at a time (btowner.h)
#include "btowner.h"

static bool PhoneToLetGo(const BtOwnerIn& in)
{
    if (in.lastAct == BTA_NONE)
        return true;   // the first step: the stack's own connects off, whether the phone is there yet or not
    return in.phone && (in.lastAct != BTA_PHONE_OFF || in.sinceAct >= kBtoPhoneOffMs);
}

static bool ObdToConnect(const BtOwnerIn& in)
{
    if (in.phone || in.obdBusy || !in.obdGone || in.hold)
        return false;
    return in.sinceAct >= (DWORD)(in.lastAct == BTA_OBD_CONNECT ? kBtoObdRetryMs : kBtoObdWaitMs);
}

// The phone we let go, not back, the adapter's link closed, no search or pairing on its way
static bool PhoneToConnect(const BtOwnerIn& in)
{
    return in.letGo && !in.phone && in.obdGone && !in.hold;
}

// The phone's owner: the adapter stopped; the phone we let go connected again once the adapter's link is closed
static int PhoneStep(const BtOwnerIn& in)
{
    if (in.obdBusy)
        return BTA_OBD_STOP;
    if (!PhoneToConnect(in))
        return BTA_NONE;
    if (in.lastAct == BTA_PHONE_CONNECT && in.sinceAct < kBtoPhoneRetryMs)
        return BTA_NONE;
    if (in.tries >= kBtoPhoneTries)
        return BTA_PHONE_GIVEUP;
    return in.sinceObd >= kBtoSettleMs ? BTA_PHONE_CONNECT : BTA_NONE;
}

int BtOwnerStep(const BtOwnerIn& in)
{
    if (in.owner != BTO_OBD)
        return PhoneStep(in);
    bool busy = in.obdBusy || !in.obdGone;
    if (!in.hold && !busy && (!in.obdAddr || in.tries >= kBtoObdTries))
        return BTA_PHONE_BACK;
    if (PhoneToLetGo(in))
        return BTA_PHONE_OFF;
    return ObdToConnect(in) ? BTA_OBD_CONNECT : BTA_NONE;
}
