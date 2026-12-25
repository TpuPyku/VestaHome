// test_plugpage.cpp - the add-ons page's tile (plugpage.cpp) on the PC (test_plugpage.bat).
#include <stdio.h>
#include "plugpage.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void Opens()
{
    bool none[3] = { false, false, false }, second[3] = { false, true, true };
    Check(PlugTileScreen(true, false, 3, second) == 1, "the first nav=1 screen (Android Auto)");
    Check(PlugTileScreen(true, false, 3, none) == 0, "no nav=1: the first screen (VestaSmartHome's settings)");
    Check(PlugTileScreen(true, false, 1, second) == 0, "only the screens it has are looked at");
    bool both[2] = { true, true };
    Check(PlugTileScreen(true, false, 2, both) == 0, "two nav=1 screens - the first");
}

static void ToSettings()
{
    bool nav[1] = { true };
    Check(PlugTileScreen(false, false, 1, nav) == kPlugTileSettings, "not connected - the settings");
    Check(PlugTileScreen(true, true, 1, nav) == kPlugTileSettings, "switched off - the settings");
    Check(PlugTileScreen(true, false, 0, nav) == kPlugTileSettings, "no screen (widgets only) - the settings");
}

static void StartsAgain()
{
    Check(PlugTileStarts(false, false, true, true), "ended by itself - started again");
    Check(!PlugTileStarts(true, false, true, true), "connected - opened, not started");
    Check(!PlugTileStarts(false, true, true, true), "switched off - the settings");
    Check(!PlugTileStarts(false, false, false, true), "never connected - the settings");
    Check(!PlugTileStarts(false, false, true, false), "started from elsewhere - the settings");
    Check(!PlugTileWaits(0, 5000), "nothing waited for");
    Check(PlugTileWaits(1000, 15999), "its screen waited for");
    Check(!PlugTileWaits(1000, 16000), "not later: the user went on");
    Check(PlugTileWaits(0xFFFFFFF0UL, 100), "over the tick's wrap");
}

int main()
{
    Opens();
    StartsAgain();
    ToSettings();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
