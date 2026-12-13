// obdwg.h - VestaHome's own OBD2 widgets (free, from its own poll: obdinfo.h ObdInfo; the user 2026-12-13): a 1x1 for
// each value, a 2x2 gauge or chart for the numbers - the looks as VestaTrip's (sensorwg.cpp SensorLookPid); the value's
// text and number, the chart's history. Drawn as an add-on's widgets (plugwg.h). Tested by test_obdwg.
#pragma once
#include "plugwg.h"

struct ObdInfo;

enum ObdVal { OV_RPM, OV_SPEED, OV_COOL, OV_LOAD, OV_THROTTLE, OV_INTAKE, OV_AMBIENT, OV_FUEL, OV_MAF, OV_VOLT, OV_MIL,
              OV_COUNT };
// A value's widgets: id (the keys' end), the title (the list, a 2x2's card), the 1x1's caption, the unit; the 2x2's
// look (PW_TEXT: only the 1x1), its scale, a chart's period (s)
struct ObdLook { const wchar_t* id; const wchar_t* title; const wchar_t* shortT; const wchar_t* unit; PwKind kind;
                 PwScale sc; int span; };
const ObdLook& ObdLookOf(int v);   // v: OV_*

// The widgets in order: each value's 1x1, then its 2x2 when it has one; k 0..ObdWgCount() - 1
enum { kObdWgMax = 2 * OV_COUNT, kObdCharts = 1 };   // kObdCharts: the 2x2 charts among them (their history's room)
int  ObdWgCount();
void ObdWgOf(int k, int* v, PwKind* kind);         // its value and look (PW_TEXT: the 1x1)
void ObdWgKey(int k, wchar_t* out, int cap);       // home.grid's key: "obd.s.rpm", "obd.g.rpm", "obd.c.maf"

// The value now: text ("—" none: -1, no voltage), true with its number; *alarm: "Check Engine" on
bool ObdValue(const ObdInfo& o, int v, wchar_t* text, int cap, float* num, bool* alarm);

// A chart's history: kPwPoints newest, a point every span / 60 s (1 at least) when there is a value
struct ObdHist { float pts[kPwPoints]; int n, sec; };
void ObdHistTick(ObdHist* h, int span, bool have, float v);   // once a second
