// test_logoflat.cpp - logoflat.cpp on the PC: a transparent logo onto white, smaller. Exit code: the failed checks.
#include <stdio.h>
#include <string.h>
#include "logoflat.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

static void TestFactor()
{
    Check(LfFactor(180, 180, 256) == 1 && LfFactor(256, 100, 256) == 1, "within: as it is");
    Check(LfFactor(257, 10, 256) == 2 && LfFactor(10, 512, 256) == 2 && LfFactor(1200, 1200, 256) == 5,
          "over: the whole factor up");
}

static void TestFlatten()
{
    // RGBA 2 x 1: navy fully transparent, red opaque
    const unsigned char rgba[8] = { 0, 0, 128, 0, 255, 0, 0, 255 };
    unsigned char out[12];
    int w = 0, h = 0;
    LfFlatten(rgba, 2, 1, 4, 256, out, &w, &h);
    Check(w == 2 && h == 1, "the size kept");
    Check(out[0] == 255 && out[1] == 255 && out[2] == 255, "transparent: white, not its hidden colour");
    Check(out[3] == 255 && out[4] == 0 && out[5] == 0, "opaque: its own colour");
    const unsigned char half[4] = { 0, 0, 0, 128 };
    LfFlatten(half, 1, 1, 4, 256, out, &w, &h);
    Check(out[0] == 127 && out[1] == 127 && out[2] == 127, "half: halfway to white");
    const unsigned char faint[4] = { 127, 0, 0, 1 };   // (rounded to the nearest: 254.99)
    LfFlatten(faint, 1, 1, 4, 256, out, &w, &h);
    Check(out[0] == 254, "rounded, not up");
    unsigned char one[4] = { 1, 2, 3, 77 }, room[4] = { 0, 0, 0, 77 };
    LfFlatten(one, 1, 1, 4, 256, room, &w, &h);
    Check(room[3] == 77, "3 bytes a pixel, no more written");
    const unsigned char ga[4] = { 10, 255, 200, 0 };   // grey + alpha
    LfFlatten(ga, 2, 1, 2, 256, out, &w, &h);
    Check(out[0] == 10 && out[1] == 10 && out[2] == 10 && out[3] == 255 && out[5] == 255, "grey with alpha");
}

static void TestSmaller()
{
    // RGBA 3 x 2 to maxSide 1: factor 3 -> 1 x 0 -> 1 x 1, the 3 x 3 block's average within the picture (its 2 rows)
    unsigned char px[3 * 2 * 4];
    memset(px, 0, sizeof(px));
    for (int i = 0; i < 6; i++) {
        px[i * 4] = (unsigned char)(i < 3 ? 30 : 90);   // red
        px[i * 4 + 3] = 255;
    }
    unsigned char out[3];
    int w = 0, h = 0;
    LfFlatten(px, 3, 2, 4, 1, out, &w, &h);
    Check(w == 1 && h == 1 && out[0] == 60 && out[1] == 0, "the block's average, within the picture");
    unsigned char big[4 * 4 * 4];
    memset(big, 255, sizeof(big));
    big[0] = 0;   // one black-red corner pixel of 16
    unsigned char o2[2 * 2 * 3];
    LfFlatten(big, 4, 4, 4, 2, o2, &w, &h);
    Check(w == 2 && h == 2 && o2[0] == 191 && o2[1] == 255 && o2[3] == 255, "2 x 2 blocks of 2 x 2");
    const unsigned char half[8] = { 0, 0, 0, 255, 1, 1, 1, 255 };   // 2 x 1 to 1 x 1: 0.5 rounds to 1
    LfFlatten(half, 2, 1, 4, 1, o2, &w, &h);
    Check(o2[0] == 1, "the average rounded to the nearest");
    const unsigned char col[8] = { 10, 0, 0, 255, 30, 0, 0, 255 };   // 1 x 2, factor 2: only its own column
    LfFlatten(col, 1, 2, 4, 1, o2, &w, &h);
    Check(w == 1 && h == 1 && o2[0] == 20, "a block wider than the picture: the picture's pixels only");
}

int main()
{
    TestFactor();
    TestFlatten();
    TestSmaller();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
