// pxaspect.h: the head unit's pixels are not square (the user 2026-12-18, measured: the lit area 153 x 83 mm for
// 800 x 480 px - a pixel 0.19125 mm wide, 0.17292 mm tall, 1.106 times wider than tall): a circle or a square drawn
// in pixels looked oval, a square cover oblong. What must keep its real proportions (icons, covers, logos, discs,
// photos) is drawn kAspNum / kAspDen (0.904) as wide in px as it is tall, centred in its place; text and rectangular
// panels stay as they are. on: the correction wanted (the unit always; the PC build's square pixels with /aspect).
// Pure, header only (test_pxaspect).
#ifndef PXASPECT_H
#define PXASPECT_H

enum { kAspNum = 415, kAspDen = 459 };   // 83 * 800 : 153 * 480 (the pixel's width over its height, upside down), reduced

// v * num / den rounded half away from zero (either sign).
static int PxAspScale(int v, int num, int den)
{
    return v < 0 ? -PxAspScale(-v, num, den) : (v * 2 * num + den) / (2 * den);
}

// A length across the screen (px, either sign) that looks as long on the unit as dx px measured upright.
static int PxAspX(int dx, bool on)
{
    return on ? PxAspScale(dx, kAspNum, kAspDen) : dx;
}

// Back: dx px across the screen measured in upright pixels (how wide a box is in a picture's own square pixels).
static int PxAspUnX(int dx, bool on)
{
    return on ? PxAspScale(dx, kAspDen, kAspNum) : dx;
}

// A picture fitted into a box bw px wide: asked of the decoder in upright pixels (PxAspUnX(bw) wide), it came tw wide
// - the width to squeeze it to (PxAspSqueeze): fill (covering the box) - the box's own; fit (all of it inside) - its
// width across, at most the box's.
static int PxAspFitW(int tw, int bw, bool fill, bool on)
{
    int w = PxAspX(tw, on);
    return fill || w > bw ? bw : w;
}

// Two pixels mixed, f of 2^bits of b: the channels apart two at a time (m1, then m2: none carries into the next).
static unsigned long PxAspBlend(unsigned long a, unsigned long b, unsigned long f, unsigned long m1, unsigned long m2,
                                int bits)
{
    unsigned long g = (1UL << bits) - f;
    return ((a & m1) * g + (b & m1) * f) >> bits & m1 | ((a & m2) * g + (b & m2) * f) >> bits & m2;
}

// f/256 of b: 0x00RRGGBB (red and blue, then green) ...
static unsigned long PxAspMix(unsigned long a, unsigned long b, int f)
{
    return PxAspBlend(a, b, f, 0xFF00FF, 0xFF00, 8);
}

// ... RGB565 (in 32 steps)
static unsigned short PxAspMix(unsigned short a, unsigned short b, int f)
{
    return (unsigned short)PxAspBlend(a, b, f >> 3, 0xF81F, 0x07E0, 5);
}

// The w x h picture's rows (top-down, packed) narrowed to dw each, in place, rows then packed dw apart: each new
// pixel the two old ones under its middle, weighed. Nothing done unless dw < w (none at all for dw <= 0). (In
// place: the new pixel x reads old ones at x or later in its row, and the rows only move back. Its middle is over
// 1.5 old pixels from the row's end: the second old one, i + 1, is always in the row.)
template <class T> static void PxAspSqueeze(T* px, int w, int h, int dw)
{
    if (dw >= w)
        return;
    for (int r = 0; r < h; r++) {
        const T* src = px + r * w;
        T* dst = px + r * dw;
        for (int x = 0; x < dw; x++) {
            int pos = (2 * x + 1) * w * 128 / dw - 128, i = pos >> 8;   // the middle in the old row, in 1/256
            dst[x] = PxAspMix(src[i], src[i + 1], pos & 255);
        }
    }
}

#endif
