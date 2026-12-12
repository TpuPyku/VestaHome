// saverlook.h - the screen saver's look (the user 2026-12-11, the mockup VestaHome_extra/skin/dusk_view/07, 08): the
// clock's place picked on a 3 x 3 grid (the date and the weather under it, the track at the bottom - up top when the
// clock is at the bottom: nothing covers another), what shows (the date, the weather, the track), the picture dimmed
// by day and at night (its own sliders). Pure: no drawing.
#pragma once
#include <wchar.h>

enum { kSaverPlaces = 9, kSaverPlaceMid = 4 };   // the clock's place: column + 3 * row; 4 the middle (as before)
enum { SAVER_SHOW_DATE = 1, SAVER_SHOW_WEATHER = 2, SAVER_SHOW_TRACK = 4, SAVER_SHOW_ALL = 7 };
enum { SAL_START, SAL_MID, SAL_END };            // the group's alignment (as the shell's AL_*)
enum { kSaverDimMax = 90 };                      // the dimming, %: 0 (as before) .. 90 in steps of 5

// Where the parts go: x and its alignment, the clock's and the date's baselines, the weather's top, the track's top
// (its icon; the text 22 lower), the speed camera's sign's middle
struct SaverLook { int x, align, clockY, dateY, wxY, trackY, camY; };

void SaverLayout(int place, int show, SaverLook* l);
const wchar_t* SaverPlaceName(int place);        // "справа вверху"
int  SaverPlaceClamp(int place);                 // the ini's place: out of range - the middle
int  SaverShowClamp(int show);                   // the ini's shown things: out of range - all
// The dimming's slider len wide: the value at x from its left, the knob's place of a value
int  SaverDimAt(int x, int len);
int  SaverDimPoint(int pct, int len);
int  SaverDimClamp(int pct);                     // the ini's value: into the range, to the nearest step
int  SaverDimNow(int dayPct, int nightPct, bool night);
int  SaverDimScale(int pct);                     // what stays of a channel, of 256
