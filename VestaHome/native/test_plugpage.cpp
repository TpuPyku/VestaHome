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

int main()
{
    Opens();
    ToSettings();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
