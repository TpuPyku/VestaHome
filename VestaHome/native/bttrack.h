// bttrack.h: the phone's music as the screens show it. Field log VL14 (2026-12-18): the phone played, the wheel's keys
// worked, but its player told no song - Android's "Not Provided" once, then nothing - and no name of the phone either:
// the home widget and the Bluetooth page showed nothing of it. Now: no song told - "Музыка с телефона"; no phone's
// name - the paired list's for its address. Pure, header only (test_bttrack).
#ifndef BTTRACK_H
#define BTTRACK_H

#include <windows.h>
#include <string.h>
#include "../../SPIPower/bt/btshm.h"   // BtState: the proxy's state

// A song's name really told (AVRCP 0x2E): not empty, not Android's "Not Provided" (its player gave none)
static bool BtTitleReal(const char* t)
{
    return t[0] && strcmp(t, "Not Provided") != 0;
}

// The phone's music worth a widget: a song told, or its stream live (A2DP 2) without one
static bool BtMusicShown(const BtState& bt)
{
    return BtTitleReal(bt.title) || bt.av == 2;
}

// The phone's name (UTF-8): the connected one's, else the paired list's for its address; "" none known
static const char* BtPhoneName(const BtState& bt)
{
    if (bt.devName[0])
        return bt.devName;
    for (int i = 0; i < bt.paired && i < BT_PAIRED && bt.devAddr[0]; i++)
        if (strcmp(bt.pairedAddr[i], bt.devAddr) == 0)
            return bt.pairedName[i];
    return "";
}

#endif
