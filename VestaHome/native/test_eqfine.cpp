// test_eqfine.cpp - eqfine.cpp on the PC (test_eqfine.bat): a slider's value (0.5 dB steps, clamped), a gain's label,
// the presets; no bass.dll - no channel attached.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "eqfine.h"

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void TestSlider()
{
    enum { TOP = 186, H = 108, MID = TOP + H / 2 };
    Check(EqSliderValue(MID, TOP, H) == 0, "the middle: 0");
    Check(EqSliderValue(TOP, TOP, H) == EQ_MAX && EqSliderValue(TOP + H, TOP, H) == -EQ_MAX, "the ends: +-12 dB");
    Check(EqSliderValue(0, TOP, H) == EQ_MAX && EqSliderValue(479, TOP, H) == -EQ_MAX, "past the ends: clamped");
    Check(EqSliderValue(MID - 1, TOP, H) == 0 && EqSliderValue(MID + 1, TOP, H) == 0, "a pixel off the middle: 0");
    Check(EqSliderValue(MID - 2, TOP, H) == 5 && EqSliderValue(MID + 2, TOP, H) == -5, "two: +-0.5 dB (rounded)");
    Check(EqSliderValue(MID - 27, TOP, H) == 60 && EqSliderValue(MID + 27, TOP, H) == -60, "a quarter: +-6 dB");
    Check(EqSliderValue(MID - 6, TOP, H) == 15 && EqSliderValue(MID + 6, TOP, H) == -15,
          "13.3 tenths: 1.5 dB (to the nearest step)");
}

static bool Label(int g, const wchar_t* want)
{
    wchar_t v[12];
    EqGainLabel(g, v, 12);
    return !wcscmp(v, want);
}

static void TestLabel()
{
    Check(Label(0, L"0"), "0");
    Check(Label(30, L"+3") && Label(-120, L"-12"), "whole dB: signed");
    Check(Label(15, L"+1,5") && Label(-25, L"-2,5"), "half dB: a comma");
    Check(Label(5, L"+0,5") && Label(-5, L"-0,5"), "+-0.5: its sign kept");
    Check(Label(-10, L"-1") && Label(115, L"+11,5"), "-1 dB not taken for -0.5; tens of dB with a half");
    wchar_t v[3];
    EqGainLabel(-25, v, 3);
    Check(!wcscmp(v, L"-2"), "cut to its room, ended");
}

static void TestPresets()
{
    Check(!wcscmp(EqPresetName(0), L"\x0420\x043e\x0432\x043d\x043e"), "the first: flat (\"Ровно\")");
    bool flat = true;
    for (int i = 0; i < EQ_BANDS; i++)
        flat = flat && EqPresetGains(0)[i] == 0;
    Check(flat, "flat: all 0");
    Check(EqPresetGains(1)[0] == 60 && EqPresetGains(4)[9] == 20, "the bass's first, the night's last");
    bool within = true;
    for (int p = 0; p < EQ_PRESETS; p++)
        for (int i = 0; i < EQ_BANDS; i++)
            within = within && EqPresetGains(p)[i] % 5 == 0 && EqPresetGains(p)[i] >= -EQ_MAX
                     && EqPresetGains(p)[i] <= EQ_MAX && EqPresetName(p)[0];
    Check(within, "every preset: named, 0.5 dB steps within +-12 dB");
}

int main()
{
    TestSlider();
    TestLabel();
    TestPresets();
    int g[EQ_BANDS] = { 0 };
    Check(!EqChanAttach(1, EQ_CHAN_PLAYER, g), "no bass.dll: not attached");
    EqChanGains(g);   // (none attached: nothing)
    printf("test_eqfine: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
