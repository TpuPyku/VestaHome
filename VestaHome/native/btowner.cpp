// btowner.cpp - Bluetooth for one device at a time (btowner.h)
#include "btowner.h"
#include <ctype.h>

static bool PhoneToLetGo(const BtOwnerIn& in)
{
    if (in.lastAct == BTA_NONE)
        return true;   // the first step: the stack's own connects off, whether the phone is there yet or not
    return in.phone && (in.lastAct != BTA_PHONE_OFF || in.sinceAct >= kBtoPhoneOffMs);
}

bool BtPhoneLinked(int hf, int av, bool panUp)
{
    return hf == 2 || av >= 1 || panUp;
}

static bool PhoneStuck(const BtOwnerIn& in)   // the handsfree stuck connecting, not restarted for it yet
{
    return in.hfStuckMs >= (DWORD)kBtoStuckMs && !in.restarted;
}

// the adapter idle and its link closed, no phone, no search or pairing on its way
static bool ObdFree(const BtOwnerIn& in)
{
    return !in.phone && !in.obdBusy && in.obdGone && !in.hold;
}

static bool ObdToConnect(const BtOwnerIn& in)
{
    if (!ObdFree(in) || (in.hfStuckMs && !in.restarted))   // (the phone connecting: waited for, or restarted once)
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
        return in.restarted ? BTA_PHONE_GIVEUP : BTA_BT_RESTART;
    return in.sinceObd >= kBtoSettleMs ? BTA_PHONE_CONNECT : BTA_NONE;
}

static const char* NextHex(const char* s)   // the next hex digit (the separators skipped), or the end
{
    while (*s && !isxdigit((unsigned char)*s))
        s++;
    return s;
}

int BtOwnerForPair(const char* asked, const char* obdAddr)
{
    const char* a = NextHex(asked);
    const char* b = NextHex(obdAddr);
    if (!*b)
        return BTO_PHONE;
    while (*a && *b && toupper((unsigned char)*a) == toupper((unsigned char)*b)) {
        a = NextHex(a + 1);
        b = NextHex(b + 1);
    }
    return !*a && !*b ? BTO_OBD : BTO_PHONE;
}

// No adapter chosen or its tries used up, its link closed, nothing on its way: Bluetooth back to the phone
static bool ObdGiveUp(const BtOwnerIn& in)
{
    bool busy = in.obdBusy || !in.obdGone;
    return !in.hold && !busy && (!in.obdAddr || in.tries >= kBtoObdTries);
}

bool BtObdListed(const char* list, int n, int step, const char* obdAddr)
{
    for (int i = 0; i < n; i++)
        if (BtOwnerForPair(list + i * step, obdAddr) == BTO_OBD)
            return true;
    return false;
}

bool BtObdUnpaired(bool refused, bool listKnown, const char* list, int n, int step, const char* obdAddr)
{
    return refused && listKnown && !BtObdListed(list, n, step, obdAddr);
}

int BtObdPairNext(int step, bool done, int result)
{
    if (!done)
        return step;
    if (step == BOP_ASKED && result == kBtoPaired)
        return BOP_REMOVE;
    return step == BOP_REMOVE ? BOP_AGAIN : BOP_NONE;
}

static int PairsAtMost(const BtOwnerIn& in)   // our pairings for what is known of the adapter
{
    if (in.unpaired)
        return kBtoObdPins;
    return in.keyLost || (in.stale && in.tries >= 2) ? 1 : 0;
}

// The adapter's way cleared first: the phone stuck connecting - Bluetooth restarted; the adapter's key lost or of
// no use, or it was never paired - paired. BTA_NONE: nothing to clear (or not now)
static int ObdClear(const BtOwnerIn& in)
{
    if (!ObdFree(in))
        return BTA_NONE;
    if (PhoneStuck(in))
        return BTA_BT_RESTART;
    return in.repairs < PairsAtMost(in) && in.lastAct == BTA_OBD_CONNECT ? BTA_OBD_PAIR : BTA_NONE;
}

static int ObdStep(const BtOwnerIn& in)
{
    if (ObdGiveUp(in))
        return BTA_PHONE_BACK;
    if (PhoneToLetGo(in))
        return BTA_PHONE_OFF;
    int clear = ObdClear(in);
    if (clear != BTA_NONE)
        return clear;
    return ObdToConnect(in) ? BTA_OBD_CONNECT : BTA_NONE;
}

int BtOwnerStep(const BtOwnerIn& in)
{
    return in.owner == BTO_OBD ? ObdStep(in) : PhoneStep(in);
}

bool BtPairOffer(bool shown, DWORD now, DWORD* until)
{
    if (shown)
        *until = (now + kBtPairOfferMs) | 1;   // (0: none)
    if (*until && (int)(*until - now) <= 0)
        *until = 0;
    return *until != 0;
}
