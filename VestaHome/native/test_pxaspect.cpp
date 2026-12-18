// pxaspect.h: the unit's pixels 1.106 times wider than tall - what keeps its real proportions drawn 0.904 as wide.
#include "pxaspect.h"
#include <stdio.h>
#include <string.h>

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void CheckInt(int got, int want, const char* what)
{
    s_checks++;
    if (got != want) {
        s_failed++;
        printf("FAIL: %s (got %d, want %d)\n", what, got, want);
    }
}

static void TestX()
{
    CheckInt(kAspNum * 160, 83 * 800, "the factor's top: 83 * 800, reduced");
    CheckInt(kAspDen * 160, 153 * 480, "the factor's bottom: 153 * 480, reduced");
    CheckInt(PxAspX(232, true), 210, "the cover 232 px tall: 209.75 -> 210 wide");
    CheckInt(PxAspX(48, true), 43, "an icon 48: 43.4 -> 43");
    CheckInt(PxAspX(11, true), 10, "a knob's radius 11: 9.95 -> 10");
    CheckInt(PxAspX(459, true), 415, "the exact ratio: 459 -> 415");
    CheckInt(PxAspX(-232, true), -210, "a length to the left: the same, negative");
    CheckInt(PxAspX(-11, true), -10, "-9.95 -> -10 (rounded away as the positive)");
    CheckInt(PxAspX(0, true), 0, "nothing stays nothing");
    CheckInt(PxAspX(1, true), 1, "one pixel stays one (0.904 rounded)");
    CheckInt(PxAspX(5, true), 5, "4.52 -> 5 (half up)");
    CheckInt(PxAspX(17, true), 15, "15.37 -> 15");
    CheckInt(PxAspX(232, false), 232, "off: as it was");
    CheckInt(PxAspX(-7, false), -7, "off, negative: as it was");
}

static void TestUnX()
{
    CheckInt(PxAspUnX(210, true), 232, "back: 210 px wide is 232.3 upright");
    CheckInt(PxAspUnX(800, true), 885, "the screen's 800 px: 884.8 upright");
    CheckInt(PxAspUnX(415, true), 459, "the exact ratio back");
    CheckInt(PxAspUnX(-415, true), -459, "negative back");
    CheckInt(PxAspUnX(-9, true), -10, "-9.95 -> -10");
    CheckInt(PxAspUnX(9, true), 10, "9.95 -> 10");
    CheckInt(PxAspUnX(0, true), 0, "nothing back");
    CheckInt(PxAspUnX(800, false), 800, "off: as it was");
    CheckInt(PxAspUnX(-3, false), -3, "off, negative: as it was");
    for (int v = -2000; v <= 2000; v++)
        if (PxAspX(PxAspUnX(v, true), true) != v) {
            CheckInt(PxAspX(PxAspUnX(v, true), true), v, "there and back gives the length again");
            break;
        }
}

static void TestFitW()
{
    // a square cover fitted (fill) into the 232 x 232 place: asked of vpic as 256 x 232, given 256 wide
    CheckInt(PxAspFitW(256, 232, true, true), 232, "fill: the box's width, whatever came");
    CheckInt(PxAspFitW(232, 232, true, false), 232, "fill, off: the box's width");
    // a 4:3 photo fitted into the viewer 800 x 342 (asked as 885 x 342): 456 x 342 upright -> 412 px wide
    CheckInt(PxAspFitW(456, 800, false, true), 412, "fit: the upright width narrowed");
    CheckInt(PxAspFitW(885, 800, false, true), 800, "fit: as wide as the box at most");
    CheckInt(PxAspFitW(884, 800, false, true), 799, "fit: 884 -> 799.2, inside");
    CheckInt(PxAspFitW(456, 800, false, false), 456, "fit, off: as it came");
    CheckInt(PxAspFitW(900, 800, false, false), 800, "fit, off: never past the box");
}

// The rows of a picture squeezed in place, against the same done into a copy (the in-place trap: a write before a read)
template <class T> static void Squeeze(T* px, int w, int h, int dw) { PxAspSqueeze(px, w, h, dw); }

static void TestSqueeze32()
{
    unsigned long row[10] = { 0x000000, 0x0A0A0A, 0x141414, 0x1E1E1E, 0x282828, 0x323232, 0x3C3C3C, 0x464646,
                              0x505050, 0x5A5A5A };   // a ramp 0, 10, ... 90 in each channel
    Squeeze(row, 10, 1, 5);
    // dst x's middle at (x + 0.5) * 2 - 0.5 = 2x + 0.5: halfway between 2x and 2x + 1
    Check(row[0] == 0x050505 && row[1] == 0x191919 && row[2] == 0x2D2D2D && row[3] == 0x414141 &&
          row[4] == 0x555555, "halved: each pixel the mean of its two");
    Check(row[5] == 0x323232, "halved: nothing written past the new row");
    unsigned long one[4] = { 0xFF0000, 0x00FF00, 0x0000FF, 0x123456 };
    Squeeze(one, 4, 1, 4);
    Check(one[0] == 0xFF0000 && one[1] == 0x00FF00 && one[2] == 0x0000FF && one[3] == 0x123456,
          "the same width: untouched");
    unsigned long two[6] = { 1, 2, 3, 4, 5, 6 };
    Squeeze(two, 3, 2, 4);
    Check(two[0] == 1 && two[5] == 6, "wider asked: untouched (only narrower)");
    Squeeze(two, 3, 2, 0);
    Check(two[0] == 1 && two[5] == 6, "nothing wide asked: untouched");
    // the channels kept apart: red to blue across - no carry from one into the next
    unsigned long rb[2] = { 0xFF00FF, 0x00FF00 };
    Squeeze(rb, 2, 1, 1);
    Check(rb[0] == 0x7F7F7F || rb[0] == 0x808080, "two into one: the mean in each channel");
    unsigned long hi[2] = { 0xFFFFFF, 0xFFFFFF };
    Squeeze(hi, 2, 1, 1);
    Check(hi[0] == 0xFFFFFF, "white stays white (no overflow, no loss)");
}

static void TestSqueezeRows()
{
    // 3 rows of 11, squeezed to 7, in place vs the copy's way: rows packed one after the other
    enum { W = 11, H = 3, DW = 7 };
    unsigned long a[W * H], ref[DW * H];
    for (int i = 0; i < W * H; i++)
        a[i] = (unsigned long)(i * 0x070503 & 0xFFFFFF);
    for (int r = 0; r < H; r++) {
        unsigned long rowc[W];
        memcpy(rowc, a + r * W, sizeof(rowc));
        Squeeze(rowc, W, 1, DW);
        memcpy(ref + r * DW, rowc, DW * sizeof(unsigned long));
    }
    unsigned long after = a[DW * H];
    Squeeze(a, W, H, DW);
    Check(!memcmp(a, ref, sizeof(ref)), "in place: each row as if done alone, packed DW apart");
    Check(a[DW * H] == after, "nothing written past the new rows");
    unsigned long edge[5] = { 10, 20, 30, 40, 250 };
    Squeeze(edge, 5, 1, 4);
    // dst 3's middle at 3.5 * 5 / 4 - 0.5 = 3.875: 40 + 0.875 * (250 - 40) = 223.75
    CheckInt((int)edge[3], 223, "between the two last source pixels, weighed");
    CheckInt((int)edge[0], 11, "the first: 0.125 past the first source pixel (11.25)");
}

static void TestSqueeze565()
{
    unsigned short row[4] = { 0x0000, 0xFFFF, 0xF800, 0x001F };   // black, white, red, blue
    Squeeze(row, 4, 1, 2);
    unsigned r0 = row[0] >> 11, g0 = row[0] >> 5 & 63, b0 = row[0] & 31;
    Check(r0 >= 15 && r0 <= 16 && g0 >= 31 && g0 <= 32 && b0 >= 15 && b0 <= 16, "565: black and white - grey");
    unsigned r1 = row[1] >> 11, g1 = row[1] >> 5 & 63, b1 = row[1] & 31;
    Check(r1 >= 15 && r1 <= 16 && g1 == 0 && b1 >= 15 && b1 <= 16, "565: red and blue - purple, no green");
    unsigned short w2[2] = { 0xFFFF, 0xFFFF };
    Squeeze(w2, 2, 1, 1);
    Check(w2[0] == 0xFFFF, "565: white stays white");
}

int main()
{
    TestX();
    TestUnX();
    TestFitW();
    TestSqueeze32();
    TestSqueezeRows();
    TestSqueeze565();
    printf("pxaspect: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
