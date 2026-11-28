// vidseek.h - where a seek of our video player goes (the user 2026-11-28: the wheel's keys did not seek by 10 s; a
// tap in the middle of the bar now and then took it to the very end).
#pragma once

enum { VID_END_ROOM = 2 };   // seconds kept before the end: the end itself is the stream's end (the next file)

// The bar's zone k of n: its share of len, kept VID_END_ROOM off the end; len not known (<= 0): -1, no seek.
double VidSeekBar(double len, int k, int n);

// A jump of step seconds (the wheel: +-10) from pos: not below 0, not past len - VID_END_ROOM (len not known: only
// not below 0).
double VidSeekJump(double pos, double len, double step);
