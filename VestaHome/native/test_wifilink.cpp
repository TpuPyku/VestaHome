// test_wifilink.cpp - the Wi-Fi link's steps (wifilink.h) on the PC: the address that counts, the scan's quiet window.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "wifilink.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void TestIp()
{
    Check(IpUsable("192.168.43.17"), "a hotspot's address: usable");
    Check(IpUsable("10.0.0.2"), "another private address: usable");
    Check(!IpUsable(""), "no address yet: not usable");
    Check(!IpUsable("0.0.0.0"), "0.0.0.0: not usable");
    Check(!IpUsable("169.254.12.7"), "APIPA (DHCP did not answer): not usable");
    Check(IpUsable("169.25.1.1") && IpUsable("16.254.1.1"), "169.254 only as the whole prefix");
    Check(IpApipa("169.254.0.1") && !IpApipa("192.168.1.2") && !IpApipa(""), "APIPA told apart");
}

// HU 2026-11-29: the attempt at 07:30:35 held the scan off; the link came only at 07:31:02, no address yet; the scan
// came back at 07:31:06 (30 s after the attempt) and took the radio off the channel during DHCP
static void TestQuietFromLatestLink()
{
    LinkTrack t;
    memset(&t, 0, sizeof(t));
    DWORD since = 0;
    t.quietTick = 1000;   // the attempt (QuietStart)
    Check(LinkStep(&t, false, "", 20000, &since) == 0, "no link yet: nothing");
    Check(LinkStep(&t, true, "", 28000, &since) == LINK_UP && since == 0, "the link up 27 s after the attempt");
    Check(!(LinkStep(&t, true, "", 32000, &since) & LINK_UNQUIET), "31 s after the attempt, 4 s after the link: still quiet");
    Check(!(LinkStep(&t, true, "", 28000 + kLinkQuietMs, &since) & LINK_UNQUIET), "30 s after the link: still quiet");
    Check(LinkStep(&t, true, "", 28001 + kLinkQuietMs, &since) == LINK_UNQUIET && !t.quietTick,
          "no address 30 s after the link: the scan back");
}

static void TestAddress()
{
    LinkTrack t;
    memset(&t, 0, sizeof(t));
    DWORD since = 0;
    t.quietTick = 1000;
    LinkStep(&t, true, "", 2000, &since);
    Check(LinkStep(&t, true, "", 5000, &since) == 0 && since == 3000, "the link without an address: since the link");
    Check(LinkStep(&t, true, "192.168.43.17", 9000, &since) == (LINK_IP | LINK_UNQUIET) && since == 7000 && t.hadIp,
          "the address: logged once, the scan back at once");
    Check(LinkStep(&t, true, "192.168.43.17", 12000, &since) == 0, "the address again: nothing new");
    Check(LinkStep(&t, false, "", 15000, &since) == LINK_LOST && since == 13000 && t.hadIp && !t.linkTick,
          "lost: since the link, with the address it had");
}

static void TestApipa()
{
    LinkTrack t;
    memset(&t, 0, sizeof(t));
    DWORD since = 0;
    t.quietTick = 1000;
    LinkStep(&t, true, "", 2000, &since);
    Check(LinkStep(&t, true, "169.254.12.7", 6000, &since) == LINK_NODHCP && !t.hadIp && t.quietTick,
          "APIPA: DHCP did not answer, no address, still quiet");
    Check(LinkStep(&t, true, "169.254.12.7", 8000, &since) == 0, "APIPA again: logged once");
    Check(LinkStep(&t, true, "192.168.43.17", 9000, &since) == (LINK_IP | LINK_UNQUIET) && t.hadIp,
          "the real address after APIPA: received");
    LinkStep(&t, false, "", 10000, &since);
    LinkStep(&t, true, "", 11000, &since);
    Check(LinkStep(&t, true, "169.254.1.1", 12000, &since) == LINK_NODHCP, "a new link: APIPA logged again");
    Check(LinkStep(&t, true, "0.0.0.0", 13000, &since) == 0 && !t.hadIp, "0.0.0.0: neither an address nor APIPA");
}

static void TestQuietAfterLostLink()
{
    LinkTrack t;
    memset(&t, 0, sizeof(t));
    DWORD since = 0;
    LinkStep(&t, true, "192.168.43.17", 1000, &since);
    LinkStep(&t, true, "192.168.43.17", 2000, &since);   // (the address)
    LinkStep(&t, false, "", 3000, &since);               // lost
    t.quietTick = 4000;                                  // a new attempt
    Check(LinkStep(&t, false, "", 5000, &since) == 0 && t.quietTick == 4000,
          "the lost link's address does not end the new attempt's quiet");
    Check(LinkStep(&t, false, "", 4001 + kLinkQuietMs, &since) == LINK_UNQUIET, "no link 30 s after the attempt: the scan back");
    Check(LinkStep(&t, true, "", 50000, &since) == LINK_UP && !t.quietTick, "a link while scanning as usual: not quiet");
}

// HU 2026-12-30: the hotspot changed its channel, WZC kept "connected" for 135 s without an address while the phone had
// no such station: nothing joined it anew
static void TestDeadLink()
{
    LinkTrack t;
    memset(&t, 0, sizeof(t));
    DWORD since = 0;
    Check(!LinkDead(t, 900000), "no link: not a dead one");
    LinkStep(&t, true, "", 1000, &since);
    Check(!LinkDead(t, 1000 + kLinkDeadMs), "15 s without an address: still waited for");
    Check(LinkDead(t, 1001 + kLinkDeadMs), "longer: dead");
    LinkStep(&t, true, "169.254.12.7", 7000, &since);
    Check(LinkDead(t, 1001 + kLinkDeadMs), "APIPA is no address: dead too");
    LinkStep(&t, true, "192.168.43.17", 20000, &since);
    Check(!LinkDead(t, 900000), "the address there: never dead");
    LinkStep(&t, false, "", 901000, &since);
    Check(!LinkDead(t, 990000), "lost: not a dead link");
    LinkStep(&t, true, "", 991000, &since);
    Check(!LinkDead(t, 992000) && LinkDead(t, 991001 + kLinkDeadMs), "a new link counts from its own start");
}

// HU 2026-12-30: the driver stuck - WZC's list frozen (-60 dBm to the last digit, the hotspot off meanwhile), 12 connects
// answered 0 and did nothing; only a reboot helped
static void TestFrozen()
{
    FrozenTrack t;
    memset(&t, 0, sizeof(t));
    Check(!Frozen(t, 900000), "nothing tried: not frozen");
    FrozenJoin(&t, -60, 1000);
    FrozenJoin(&t, -60, 40000);
    FrozenJoin(&t, -60, 80000);
    Check(!Frozen(t, 900000), "three connects: not yet");
    FrozenJoin(&t, -60, 100000);
    Check(!Frozen(t, 1000 + kFrozenMs - 1), "four connects, but quickly (taps): not yet");
    Check(Frozen(t, 1000 + kFrozenMs), "four over two minutes at the same level: frozen");
    FrozenSeen(&t, -60);
    Check(Frozen(t, 200000), "the same level seen: still");
    FrozenSeen(&t, 0);
    Check(Frozen(t, 200000), "not in the list for a moment (the join's own): still");
    FrozenSeen(&t, -61);
    Check(!Frozen(t, 900000), "the level moved: the scan works");
    for (DWORD i = 0; i < 4; i++)
        FrozenJoin(&t, i < 2 ? -60 : -62, 1000 + i * 60000);
    Check(!Frozen(t, 900000), "another level at a connect: counted anew");
}

int main()
{
    TestIp();
    TestQuietFromLatestLink();
    TestAddress();
    TestApipa();
    TestQuietAfterLostLink();
    TestDeadLink();
    TestFrozen();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
