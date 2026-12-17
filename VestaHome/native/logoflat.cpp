// logoflat.cpp - a transparent logo onto white, smaller. See logoflat.h.
#include "logoflat.h"

int LfFactor(int w, int h, int maxSide)
{
    int side = w > h ? w : h;
    return side > maxSide ? (side + maxSide - 1) / maxSide : 1;
}

// One pixel's colour c (0..255) with its alpha a over white.
static int OverWhite(int c, int a)
{
    return (c * a + 255 * (255 - a) + 127) / 255;
}

// The block of f x f pixels at bx, by (within the picture) over white, its average into rgb.
static void Block(const unsigned char* px, int w, int h, int ch, int f, int bx, int by, unsigned char* rgb)
{
    int sum[3] = { 0, 0, 0 }, n = 0;
    for (int sy = by; sy < by + f && sy < h; sy++)
        for (int sx = bx; sx < bx + f && sx < w; sx++, n++) {
            const unsigned char* p = px + (sy * w + sx) * ch;
            for (int k = 0; k < 3; k++)
                sum[k] += OverWhite(p[ch == 4 ? k : 0], p[ch - 1]);
        }
    for (int k = 0; k < 3; k++)
        rgb[k] = (unsigned char)((sum[k] + n / 2) / n);
}

void LfFlatten(const unsigned char* px, int w, int h, int ch, int maxSide, unsigned char* out, int* ow, int* oh)
{
    int f = LfFactor(w, h, maxSide);
    *ow = w / f > 0 ? w / f : 1;
    *oh = h / f > 0 ? h / f : 1;
    for (int y = 0; y < *oh; y++)
        for (int x = 0; x < *ow; x++)
            Block(px, w, h, ch, f, x * f, y * f, out + (y * *ow + x) * 3);
}
