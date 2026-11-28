// areasig.h - a rectangle of the back buffer as one number (FNV-1a over its pixels): RedrawArea tells whether its
// pixels changed without a copy of them (it took a malloc each call - PLAN, the load).
#pragma once

// bits: a bottom-up DIB of `stride` pixels a row and `height` rows; the rectangle [l, r) x [t, b), top-down rows.
unsigned AreaSig(const unsigned long* bits, int stride, int height, int l, int t, int r, int b);
