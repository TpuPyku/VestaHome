// bg565.h - the skin's background of all screens ([images] background_all, the user 2026-12-11: the full-size picture
// on every screen, 750 KB allowed) kept in 16 bits, RGB565: half of a copy in the frame's pixels, and one copy for day
// and night (each row darkened as it goes into the frame, no night copy). The theme's picture is dithered to the
// values 16 bits keep, so it comes back exactly.
#pragma once
#include <windows.h>

// A pixel packed: 5-6-5 bits (the low ones dropped).
inline WORD Bg565(int r, int g, int b)
{
    return (WORD)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

// A pixel into the frame's 0x00RRGGBB: each channel widened (its top bits repeated below: 0 -> 0, the top -> 255); at
// night a third darker (as the frame's DimPix).
inline DWORD Bg565Pix(int v, bool night)
{
    int r = v >> 11, g = (v >> 5) & 63, b = v & 31;
    r = (r << 3) | (r >> 2);
    g = (g << 2) | (g >> 4);
    b = (b << 3) | (b >> 2);
    if (night) {
        r = r * 2 / 3;
        g = g * 2 / 3;
        b = b * 2 / 3;
    }
    return ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b;
}

// The row's pixels [x0, x1) of src into the frame's dst (the same x), each as Bg565Pix.
inline void Bg565Row(DWORD* dst, const WORD* src, int x0, int x1, bool night)
{
    for (int x = x0; x < x1; x++)
        dst[x] = Bg565Pix(src[x], night);
}
