// wifilink.h - the Wi-Fi link's steps (wifi.cpp): the link up, the address, lost, and when the periodic scan held off
// while a connection is made (RefreshQuiet) comes back. Plain decisions, tested on the PC (test_wifilink).
#ifndef WIFILINK_H
#define WIFILINK_H

#include <string.h>

enum { kLinkQuietMs = 30000 };   // the periodic scan held off that long at most

// 169.254.x.x: the address the stack gives itself when DHCP did not answer (APIPA)
static bool IpApipa(const char* ip)
{
    return !strncmp(ip, "169.254.", 8);
}

// An address the link can carry the internet with: not "" (none yet), not 0.0.0.0, not APIPA (HU 2026-11-29: a
// 169.254 counted as "received" - the scan came back during DHCP, the BT modem stayed off)
static bool IpUsable(const char* ip)
{
    return ip[0] && strcmp(ip, "0.0.0.0") && !IpApipa(ip);
}

struct LinkTrack {
    DWORD linkTick;    // the link up since then (0: no link)
    DWORD quietTick;   // the periodic scan held off since then (0: scanning as usual)
    bool  hadIp;       // the link got a usable address (kept after the link is lost: the log of the loss)
    bool  noDhcp;      // its APIPA address logged
};

// The events of one poll: what to log, LINK_UNQUIET - the periodic scan back (RefreshQuiet(false))
enum { LINK_UP = 1, LINK_IP = 2, LINK_NODHCP = 4, LINK_LOST = 8, LINK_UNQUIET = 16 };

// The link just came up: the quiet window restarts from it
static int LinkUp(LinkTrack* t, DWORD now)
{
    t->linkTick = now;
    t->hadIp = t->noDhcp = false;
    if (t->quietTick)
        t->quietTick = now;
    return LINK_UP;
}

// The link up without a usable address yet: the address now, or DHCP's silence (once a link)
static int LinkAddress(LinkTrack* t, const char* ip)
{
    if (IpUsable(ip)) {
        t->hadIp = true;
        return LINK_IP;
    }
    if (t->noDhcp || !IpApipa(ip))
        return 0;
    t->noDhcp = true;
    return LINK_NODHCP;
}

// The quiet window over: the current link has its address, or kLinkQuietMs went by (the attempt or the link failed)
static bool LinkQuietOver(const LinkTrack& t, DWORD now)
{
    return t.quietTick && ((t.linkTick && t.hadIp) || now - t.quietTick > kLinkQuietMs);
}

// One poll: connected - the link is up now, ip - the adapter's address ("" none); since - ms since the link came up
// (0: no link). The quiet window counts from the latest link (HU 2026-11-29: from the first attempt it ended 4 s after
// a slow hotspot's link came up, before its address): over once the address is there or kLinkQuietMs after it.
static int LinkStep(LinkTrack* t, bool connected, const char* ip, DWORD now, DWORD* since)
{
    int ev = 0;
    *since = 0;
    if (connected) {
        if (!t->linkTick)
            ev |= LinkUp(t, now);
        *since = now - t->linkTick;
        if (!t->hadIp)
            ev |= LinkAddress(t, ip);
    } else if (t->linkTick) {
        *since = now - t->linkTick;
        t->linkTick = 0;
        ev |= LINK_LOST;
    }
    if (LinkQuietOver(*t, now)) {
        t->quietTick = 0;
        ev |= LINK_UNQUIET;
    }
    return ev;
}

#endif
