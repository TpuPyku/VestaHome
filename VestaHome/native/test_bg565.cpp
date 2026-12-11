// test_bg565.cpp - the background of all screens kept in 16 bits (bg565.h): packed, a row back into the frame's
// pixels (day, night), on the PC.
#include <windows.h>
#include <stdio.h>
#include "bg565.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

int main()
{
    Check(Bg565(0, 0, 0) == 0 && Bg565(255, 255, 255) == 0xFFFF, "black, white");
    Check(Bg565(0xF8, 0, 0) == 0xF800 && Bg565(0, 0xFC, 0) == 0x07E0 && Bg565(0, 0, 0xF8) == 0x001F,
          "each channel in its bits");
    Check(Bg565(0x0F, 0x07, 0x0F) == ((1 << 11) | (1 << 5) | 1), "the low bits dropped");
    // a theme's picture is dithered to the values 16 bits keep (the top bits repeated below): back exactly
    WORD src[6] = { 0, Bg565(0x84, 0x82, 0x84), Bg565(255, 255, 255), Bg565(0x08, 0x04, 0x08), Bg565(0x7B, 0x7D, 0x7B),
                   0 };
    DWORD row[6] = { 1, 1, 1, 1, 1, 1 };
    Bg565Row(row, src, 1, 5, false);   // (src: the row's pixels, the same x)
    Check(row[0] == 1 && row[5] == 1, "only [x0, x1) written");
    Check(row[1] == 0x00848284 && row[2] == 0x00FFFFFF && row[3] == 0x00080408 && row[4] == 0x007B7D7B,
          "the 16-bit values back as they were");
    Bg565Row(row, src, 1, 3, true);
    Check(row[1] == ((0x84 * 2 / 3) << 16 | (0x82 * 2 / 3) << 8 | (0x84 * 2 / 3)) && row[2] == 0x00AAAAAA,
          "night: a third darker");
    Check(row[3] == 0x00080408, "night: past x1 untouched");
    Check(Bg565Pix(src[1], false) == 0x00848284 && Bg565Pix(src[2], true) == 0x00AAAAAA,
          "one pixel: as the row's, day and night");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
