// carcan.cpp - the car's sensors from the CAN module's state (carcan.h)
#include <windows.h>
#include <stdio.h>
#include "vcan3.h"
#include "carcan.h"

static bool Num(wchar_t* v, int n, int x, const wchar_t* unit)
{
    _snwprintf(v, n, L"%d %s", x, unit);
    v[n - 1] = 0;
    return true;
}

bool CarCanText(int id, const VCan3* c, wchar_t* v, int n)
{
    switch (id) {
    case CARCAN_RPM:   return c->hasRpm && Num(v, n, c->rpm, L"об/мин");
    case CARCAN_COOL:  return c->hasCool && Num(v, n, c->coolC, L"°C");
    case CARCAN_KMH:   return c->hasCar && Num(v, n, c->carKmh100 / 100, L"км/ч");
    case CARCAN_AIR:   return c->hasAir && Num(v, n, c->airC, L"°C");
    case CARCAN_RANGE: return c->hasFuel && Num(v, n, c->rangeKm, L"км");
    case CARCAN_FUEL:
        if (!c->hasFuel)
            return false;
        _snwprintf(v, n, c->fuel2 & 1 ? L"%d,5 л" : L"%d л", c->fuel2 / 2);
        v[n - 1] = 0;
        return true;
    }
    return false;
}
