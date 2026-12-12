// plugwg.cpp - an add-on's widget on the main screen (VestaHome API 3, docs/plugin-api.md 4): the fields it sends read
// (cells=, kind=, num=, points=) and the numbers it is drawn by (the arc's share and its warning, the chart's scale,
// the numbers' text, the chart's period). Tested by test_plugwg.
#pragma once

enum PwKind { PW_TEXT, PW_GAUGE, PW_CHART };
enum { kPwPoints = 60 };   // the chart's history: the newest numbers kept

// min= / max= / warn= / warnlow=, each when given
struct PwScale { float lo, hi, warn, warnLow; bool hasLo, hasHi, hasWarn, hasWarnLow; };

PwKind PwKindOf(const wchar_t* v);                // "gauge", "chart"; anything else - text
bool   PwCells(const wchar_t* v, int* w, int* h);  // "WxH", 1..6 x 1..4; false (unchanged): not that
bool   PwNum(const wchar_t* v, float* out);        // a number, the point decimal ("7.4", "-40"); false: not one
int    PwPoints(const wchar_t* v, float* out, int cap);   // "7.1,7.3,..": the last cap numbers, a bad one passed over

bool  PwWarned(const PwScale& s, float v);         // at warn or above / at warnlow or below
float PwGaugeShare(const PwScale& s, float v);     // the arc's lit part 0..1 of min..max (not given: 0..100)
void  PwMinMax(const float* p, int n, float* mn, float* mx);   // n > 0
// The chart's scale: min / max when given, else the data's with a tenth of room (flat data: a tenth of the value)
void  PwRange(const PwScale& s, const float* p, int n, float* lo, float* hi);
int   PwY(float v, float lo, float hi, int top, int h);   // v's pixel row in top..top+h (hi at the top), clamped

// The arc on a w x h card under its caption: radius r (the scale's dots; the track at r - 10), centre cx, cy; the
// number's font big and baseline, the unit's baseline and widest; min / max under the arc's ends (ex from cx, baseline
// ly). The number and the unit stay inside the track, kPwGap from its inner edge.
enum { kPwCaption = 38, kPwGap = 6 };
struct PwGauge { int r, cx, cy, big, base, ubase, uw, ex, ly; };
typedef int (*PwWidthFn)(void* ctx, const wchar_t* s, int size);   // s's width in pixels at that font size
int  PwChord(int ri, int dy);                      // the width of a circle of radius ri dy from its centre (0: past it)
void PwGaugeLayout(int x, int y, int w, int h, const wchar_t* v, bool unit, PwWidthFn width, void* ctx, PwGauge* g);

void PwNumText(float v, wchar_t* out, int cap);    // "7,4", "2566", "-40": one decimal at most, a comma
void PwSpanText(int s, wchar_t* out, int cap);     // the chart's period: "45 с", "10 мин", "1 ч", "1 ч 30 мин"
