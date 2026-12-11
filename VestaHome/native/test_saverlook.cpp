// test_saverlook.cpp - the saver's look (saverlook.cpp): the clock's place, what shows, the dimming (test_saverlook.bat).
#include <windows.h>
#include <stdio.h>
#include "saverlook.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static SaverLook Look(int place, int show)
{
    SaverLook l;
    SaverLayout(place, show, &l);
    return l;
}

static void Places()
{
    SaverLook m = Look(kSaverPlaceMid, SAVER_SHOW_ALL);   // as it was: the middle, the track at the bottom
    Check(m.x == 400 && m.align == SAL_MID && m.clockY == 218 && m.dateY == 270 && m.wxY == 300,
          "middle: the clock, the date, the weather where they were");
    Check(m.trackY == 424 && m.camY == 70, "middle: the track at the bottom, the camera's sign above the clock");
    Check(Look(0, SAVER_SHOW_ALL).x == 40 && Look(0, SAVER_SHOW_ALL).align == SAL_START, "left column: from the left");
    Check(Look(2, SAVER_SHOW_ALL).x == 760 && Look(2, SAVER_SHOW_ALL).align == SAL_END, "right column: to the right");
    Check(Look(7, SAVER_SHOW_ALL).x == 400 && Look(7, SAVER_SHOW_ALL).align == SAL_MID, "middle column: centred");
    SaverLook t = Look(2, SAVER_SHOW_ALL), b = Look(8, SAVER_SHOW_ALL);
    Check(t.clockY < m.clockY && m.clockY < b.clockY, "rows: top, middle, bottom");
    Check(t.clockY - 100 >= 0, "top: the clock's digits (132 px) on the screen");
    Check(t.trackY == 424 && t.camY > t.wxY + 96, "top: the track at the bottom, the camera's sign under the weather");
    Check(b.trackY < 60 && b.camY > b.trackY + 30 + 44 && b.camY + 44 < b.clockY - 96,
          "bottom: the track up top, the camera's sign between it and the clock");
    Check(b.wxY + 96 <= 480 && b.trackY + 30 < b.clockY - 96, "bottom: the weather on the screen, the track clear of it");
    for (int p = 0; p < kSaverPlaces; p++) {
        SaverLook l = Look(p, SAVER_SHOW_ALL);
        bool trackBelow = l.trackY > l.clockY;
        Check(trackBelow ? l.trackY >= l.wxY + 96 : l.trackY + 30 < l.clockY - 96, "every place: the track not under the group");
    }
    Check(Look(6, SAVER_SHOW_ALL).clockY == b.clockY && Look(7, SAVER_SHOW_ALL).clockY == b.clockY &&
          Look(3, SAVER_SHOW_ALL).clockY == m.clockY, "rows: by threes");
    Check(b.trackY == 16, "bottom: the track at the very top");
    Check(Look(-1, SAVER_SHOW_ALL).clockY == m.clockY && Look(9, SAVER_SHOW_ALL).x == m.x, "out of range: the middle");
}

static void Shown()
{
    SaverLook all = Look(kSaverPlaceMid, SAVER_SHOW_ALL), nodate = Look(kSaverPlaceMid, SAVER_SHOW_WEATHER);
    Check(nodate.wxY == all.clockY + 40 && nodate.wxY < all.wxY, "no date: the weather up in its place");
    Check(Look(kSaverPlaceMid, SAVER_SHOW_DATE).wxY == all.wxY, "the date shown: the weather under it");
}

static void Dim()
{
    Check(SaverDimAt(0, 160) == 0 && SaverDimAt(160, 160) == kSaverDimMax && SaverDimAt(80, 160) == 45,
          "slider: the ends, the middle");
    Check(SaverDimAt(-5, 160) == 0 && SaverDimAt(300, 160) == kSaverDimMax, "slider: past the ends - theirs");
    Check(SaverDimAt(9, 160) == 5 && SaverDimAt(4, 160) == 0, "slider: in steps of 5, the nearest");
    Check(SaverDimPoint(0, 160) == 0 && SaverDimPoint(kSaverDimMax, 160) == 160 && SaverDimPoint(45, 160) == 80,
          "slider: the knob's place");
    bool back = true;
    for (int v = 0; v <= kSaverDimMax; v += 5)
        back = back && SaverDimAt(SaverDimPoint(v, 160), 160) == v;
    Check(back, "slider: there and back");
    Check(SaverDimClamp(-3) == 0 && SaverDimClamp(95) == kSaverDimMax && SaverDimClamp(37) == 35 &&
          SaverDimClamp(38) == 40, "clamp: the ini's value into the range, in steps");
    Check(SaverDimNow(20, 60, false) == 20 && SaverDimNow(20, 60, true) == 60, "now: by day, at night");
    Check(SaverDimScale(0) == 256 && SaverDimScale(50) == 128 && SaverDimScale(kSaverDimMax) == 26,
          "scale: of 256 what stays");
}

static void Names()
{
    Check(!wcscmp(SaverPlaceName(2), L"справа вверху") && !wcscmp(SaverPlaceName(4), L"в центре") &&
          !wcscmp(SaverPlaceName(6), L"слева внизу"), "names: the corners, the middle");
    Check(!wcscmp(SaverPlaceName(1), L"вверху по центру") && !wcscmp(SaverPlaceName(3), L"слева по центру"),
          "names: the edges' middles");
    Check(!wcscmp(SaverPlaceName(-1), L"в центре") && !wcscmp(SaverPlaceName(9), L"в центре"), "names: out of range");
    Check(SaverPlaceClamp(-1) == kSaverPlaceMid && SaverPlaceClamp(9) == kSaverPlaceMid && SaverPlaceClamp(0) == 0 &&
          SaverPlaceClamp(8) == 8, "clamp: the ini's place");
    Check(SaverShowClamp(-1) == SAVER_SHOW_ALL && SaverShowClamp(8) == SAVER_SHOW_ALL && SaverShowClamp(0) == 0 &&
          SaverShowClamp(5) == 5 &&
          SaverShowClamp(SAVER_SHOW_ALL) == SAVER_SHOW_ALL, "clamp: the ini's shown things");
}

int main()
{
    Places();
    Shown();
    Dim();
    Names();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
