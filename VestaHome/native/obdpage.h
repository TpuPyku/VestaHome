// obdpage.h - Settings -> Car -> "OBD2-адаптер" (the user 2026-12-30: one page for Bluetooth and Wi-Fi adapters, the
// adapter found by itself): what a device's or a network's name says, the search's end, the page's state. Pure
// (test_obdpage.bat); the page is vh_obdpage.inc.
#ifndef VESTA_OBDPAGE_H
#define VESTA_OBDPAGE_H

#include <string.h>
#include "obdinfo.h"

// An ELM327 adapter by its name (a Bluetooth device's, a Wi-Fi network's): "OBDII", "WiFi_OBDII", "V-LINK"...
static bool ObdNameLike(const char* name)
{
    static const char* const kNames[] = { "OBD", "ELM327", "V-LINK", "VLINK", "VGATE", "VIECAR", "KONNWEI", "VEEPEAK",
                                          "CARISTA", "CLKDEVICES", "PLXDEVICES", "KIWI" };
    char up[64];
    int n = 0;
    for (; name[n] && n < 63; n++)
        up[n] = name[n] >= 'a' && name[n] <= 'z' ? (char)(name[n] - 32) : name[n];
    up[n] = 0;
    for (int i = 0; i < (int)(sizeof(kNames) / sizeof(kNames[0])); i++)
        if (strstr(up, kNames[i]))
            return true;
    return false;
}

struct ObdNames { const char* first; int step, n; };   // n names, each `step` bytes from the last

static const char* ObdNameAt(const ObdNames& l, int i)
{
    return l.first + i * l.step;
}

// The first adapter by its name from `from` on, -1 none
static int ObdNameNext(const ObdNames& l, int from)
{
    for (int i = from; i < l.n; i++)
        if (ObdNameLike(ObdNameAt(l, i)))
            return i;
    return -1;
}

// The search ended: the only adapter by its name -> its index; none in sight at all, or the user has to choose
enum { OBS_NOBODY = -1, OBS_CHOOSE = -2 };
static int ObdSearchPick(const ObdNames& l)
{
    if (l.n <= 0)
        return OBS_NOBODY;
    int i = ObdNameNext(l, 0);
    return i >= 0 && ObdNameNext(l, i + 1) < 0 ? i : OBS_CHOOSE;
}

// The search inside "Сопряжение": none, going on, its devices shown for the user to choose
enum { OBF_NONE, OBF_SEARCH, OBF_CHOOSE };

enum { OPG_OFF,       // no Bluetooth / no Wi-Fi
       OPG_NONE,      // no adapter known
       OPG_FOUND,     // found, not connected
       OPG_SEARCH, OPG_CHOOSE, OPG_PAIRING,   // "Сопряжение"
       OPG_NET,       // Wi-Fi: the adapter's network waited for
       OPG_CONNECTING, OPG_ON,
       OPG_FAILED };  // no answer

struct ObdPageIn {
    bool up;        // Bluetooth / Wi-Fi works
    bool mine;      // the driver's link (now or last) is this page's kind
    int  obd;       // OBD_* (obdinfo.h)
    int  find;      // OBF_*
    bool pairing;
    bool found;     // an adapter chosen (Bluetooth), its network in sight (Wi-Fi)
    bool want;      // to be connected: Bluetooth is the adapter's, the Wi-Fi adapter on
    bool net;       // the unit in the adapter's network (Bluetooth: always true)
    bool failed;    // every try used up
    bool phone;     // Bluetooth: a phone connected
};

static int ObdPageBusy(const ObdPageIn& in)   // wanted: on its way
{
    return in.failed ? OPG_FAILED : in.net ? OPG_CONNECTING : OPG_NET;
}

static int ObdPageState(const ObdPageIn& in)
{
    if (!in.up)
        return OPG_OFF;
    if (in.mine && in.obd == OBD_ON)
        return OPG_ON;
    if (in.find != OBF_NONE)
        return in.find == OBF_SEARCH ? OPG_SEARCH : OPG_CHOOSE;
    if (in.pairing)
        return OPG_PAIRING;
    if (in.want)
        return ObdPageBusy(in);
    return !in.found ? OPG_NONE : in.failed ? OPG_FAILED : OPG_FOUND;
}

// The buttons off, "Подключён телефон" under them (the user 2026-12-30): Bluetooth keeps one device, the phone is let
// go by the user first - and never connected again by itself, or its coming back would break the next try unseen
static bool ObdPhoneInWay(const ObdPageIn& in, int state)   // state: ObdPageState's
{
    return in.phone && !in.want && (state == OPG_NONE || state == OPG_FOUND || state == OPG_FAILED);
}

#endif
