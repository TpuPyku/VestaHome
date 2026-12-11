// colorwheel.h - the accent of one's own (the mockup VestaHome_extra/skin/dusk_view/06d_accent_wheel, the user
// 2026-12-11): picked on a colour wheel - the hue round it (red at the right, yellow up-right), the saturation from its
// middle out, the brightness on a bar. The same wheel as VestaTrip's car colour (its colorwheel, 16c4380: the math
// copied, its file line left there). Pure: no drawing, no files.
#pragma once
#include <wchar.h>

enum { kHues = 360, kSatMax = 100, kValMax = 100 };   // the hue in degrees 0..359, the saturation and value 0..100

struct Hsv { int h, s, v; };

unsigned long HsvRgb(const Hsv* c);                  // 0xRRGGBB
void RgbHsv(unsigned long rgb, Hsv* c);              // (grey: hue 0)

// The wheel of radius r, a point (dx, dy) from its middle (screen's: y down): within it, a finger's slack more
bool WheelIn(int dx, int dy, int r, int slack);
// Its hue and saturation (outside the wheel: its edge's - a drag past it); c->v kept
void WheelAt(int dx, int dy, int r, Hsv* c);
// Where c's hue and saturation sit on it
void WheelPoint(const Hsv* c, int r, int* dx, int* dy);
// The brightness bar len wide: the value at x from its left (past its ends: theirs), and back
int  BarAt(int x, int len);
int  BarPoint(int v, int len);
// "#40C8FF" (8 with its 0)
void ColorHex(unsigned long rgb, wchar_t* out, int cap);
// The ini's "40C8FF" (a "#" before it allowed): the colour, -1 not six hex digits up to the end
long ColorParse(const wchar_t* s);
