// test_carcan.cpp - the car's sensors from the CAN module's state (carcan.cpp) on the PC (test_carcan.bat).
#include <windows.h>
#include <stdio.h>
#include "vcan3.h"
#include "carcan.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

static bool Is(int id, const VCan3* c, const wchar_t* want)
{
    wchar_t v[32];
    return CarCanText(id, c, v, 32) && !wcscmp(v, want);
}

static void Values()
{
    VCan3 c;
    VCan3Init(&c);
    c.hasRpm = true, c.rpm = 812;
    c.hasCool = true, c.coolC = 91;
    c.hasCar = true, c.carKmh100 = 10099;
    c.hasAir = true, c.airC = -7;
    c.hasFuel = true, c.fuel2 = 53, c.rangeKm = 412;
    Check(Is(CARCAN_RPM, &c, L"812 об/мин"), "revs");
    Check(Is(CARCAN_COOL, &c, L"91 °C"), "coolant");
    Check(Is(CARCAN_KMH, &c, L"100 км/ч"), "speed: whole km/h");
    Check(Is(CARCAN_AIR, &c, L"-7 °C"), "outside, below 0");
    Check(Is(CARCAN_FUEL, &c, L"26,5 л"), "tank: litres, a half");
    c.fuel2 = 52;
    Check(Is(CARCAN_FUEL, &c, L"26 л"), "tank: whole litres");
    Check(Is(CARCAN_RANGE, &c, L"412 км"), "range");
    wchar_t v[4];
    Check(CarCanText(CARCAN_FUEL, &c, v, 4) && !wcscmp(v, L"26 "), "tank: cut to the room");
}

static void None()
{
    VCan3 c;
    VCan3Init(&c);
    wchar_t v[32] = L"x";
    int ids[6] = { CARCAN_RPM, CARCAN_COOL, CARCAN_KMH, CARCAN_AIR, CARCAN_FUEL, CARCAN_RANGE };
    for (int i = 0; i < 6; i++)
        Check(!CarCanText(ids[i], &c, v, 32), "none from the module - false (OBD's then)");
    c.hasRpm = c.hasCool = c.hasCar = c.hasAir = c.hasFuel = true;
    Check(!CarCanText(0, &c, v, 32) && !CarCanText(8, &c, v, 32) && !CarCanText(17, &c, v, 32),
          "not the module's sensor - false");
    c.rpm = 812;
    Check(CarCanText(CARCAN_RPM, &c, v, 6) && !wcscmp(v, L"812 о"), "cut to the room");
}

int main()
{
    Values();
    None();
    printf("test_carcan: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
