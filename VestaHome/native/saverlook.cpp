// saverlook.cpp - the screen saver's look (saverlook.h)
#include "saverlook.h"

static int Clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

int SaverPlaceClamp(int place)
{
    return place >= 0 && place < kSaverPlaces ? place : kSaverPlaceMid;
}

int SaverShowClamp(int show)
{
    return show >= 0 && show <= SAVER_SHOW_ALL ? show : SAVER_SHOW_ALL;
}

// A row's clock baseline (the clock 132 px, the weather's picture and text ~96 under its top), the camera's sign
static const int kClockY[3] = { 122, 218, 290 }, kCamY[3] = { 360, 70, 110 };
static const int kColX[3] = { 40, 400, 760 };

void SaverLayout(int place, int show, SaverLook* l)
{
    place = SaverPlaceClamp(place);
    int col = place % 3, row = place / 3;
    l->x = kColX[col];
    l->align = col;   // (SAL_START, SAL_MID, SAL_END)
    l->clockY = kClockY[row];
    l->dateY = l->clockY + 52;
    l->wxY = l->clockY + ((show & SAVER_SHOW_DATE) ? 82 : 40);
    l->trackY = row == 2 ? 16 : 424;
    l->camY = kCamY[row];
}

const wchar_t* SaverPlaceName(int place)
{
    static const wchar_t* const kNames[kSaverPlaces] = {
        L"слева вверху", L"вверху по центру", L"справа вверху", L"слева по центру", L"в центре",
        L"справа по центру", L"слева внизу", L"внизу по центру", L"справа внизу" };
    return kNames[SaverPlaceClamp(place)];
}

enum { kDimStep = 5, kDimSteps = kSaverDimMax / kDimStep };

int SaverDimAt(int x, int len)
{
    x = Clamp(x, 0, len);
    return (x * kDimSteps * 2 + len) / (2 * len) * kDimStep;
}

int SaverDimPoint(int pct, int len)
{
    return (pct / kDimStep * len * 2 + kDimSteps) / (2 * kDimSteps);
}

int SaverDimClamp(int pct)
{
    return Clamp((pct + kDimStep / 2) / kDimStep * kDimStep, 0, kSaverDimMax);
}

int SaverDimNow(int dayPct, int nightPct, bool night)
{
    return night ? nightPct : dayPct;
}

int SaverDimScale(int pct)
{
    return (256 * (100 - pct) + 50) / 100;
}
