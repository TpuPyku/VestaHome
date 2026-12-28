// vidseek.h - where a seek of our video player goes (the bar; the wheel's keys, when set so: 10 s - the user
// 2026-12-28) and when the video is parked. A tap in the middle of the bar once took it to the very end (2026-11-28).
#pragma once

enum { VID_END_ROOM = 2 };   // seconds kept before the end: the end itself is the stream's end (the next file)

// The bar's zone k of n: its share of len, kept VID_END_ROOM off the end; len not known (<= 0): -1, no seek.
double VidSeekBar(double len, int k, int n);

// The wheel's key: s seconds on (back: below 0) from pos, within 0 .. the same room; len not known: -1, no seek.
enum { VID_WHEEL_S = 10 };
double VidSeekStep(double len, double pos, int s);

// The finger's x on the bar from x0, w long: 0 .. w (the tester 2026-12-09: the bar dragged - one zone, the seek where
// the finger leaves it; was 20 zones, a drag over two of them did nothing).
int VidBarK(int x, int x0, int w);

// VidSync's parking (vh_video.inc): the picture is a hardware overlay, so a video not shown is stopped ("parked", its
// place kept) and opened again from there when shown. wnd: our picture's window made yet (none at the start: the
// tester 2026-12-09 - the video kept from before the start stayed black, no bar, as no window was made to open it).
enum { VPS_NONE, VPS_PARK, VPS_UNPARK };
int VidParkStep(bool wnd, bool open, bool show, bool parked);

