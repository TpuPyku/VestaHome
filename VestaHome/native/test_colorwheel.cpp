// test_colorwheel.cpp - the accent of one's own: the wheel, the bar, the colour's text (colorwheel.cpp), on the PC
// (test_colorwheel.bat).
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "colorwheel.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static unsigned long Rgb(int h, int s, int v)
{
    Hsv c = { h, s, v };
    return HsvRgb(&c);
}

static bool IsHsv(unsigned long rgb, int h, int s, int v)
{
    Hsv c;
    RgbHsv(rgb, &c);
    return c.h == h && c.s == s && c.v == v;
}

static void ToRgb()
{
    Check(Rgb(0, 100, 100) == 0xFF0000 && Rgb(120, 100, 100) == 0x00FF00 && Rgb(240, 100, 100) == 0x0000FF,
          "rgb: red, green, blue");
    Check(Rgb(60, 100, 100) == 0xFFFF00 && Rgb(180, 100, 100) == 0x00FFFF && Rgb(300, 100, 100) == 0xFF00FF,
          "rgb: yellow, cyan, magenta");
    Check(Rgb(0, 0, 100) == 0xFFFFFF && Rgb(200, 0, 50) == 0x808080 && Rgb(77, 60, 0) == 0, "rgb: white, grey, black");
    Check(Rgb(30, 100, 100) == 0xFF8000, "rgb: orange - half way to yellow");
    Check(Rgb(199, 75, 100) == 0x40C2FF, "rgb: the mockup's blue (python colorsys: 64, 194, 255)");
    Check(Rgb(330, 50, 80) == 0xCC6699, "rgb: a pink at 80 % (colorsys: 204, 102, 153)");
    Check(Rgb(359, 100, 100) == 0xFF0004, "rgb: the hue's last degree - back to red");
    Check(Rgb(0, 1, 81) == 0xCFCCCC && Rgb(61, 1, 10) == 0x191A19,
          "rgb: a hair under the half - down (colorsys: 204.49, 25.496)");
}

static void ToHsv()
{
    Check(IsHsv(0xFF0000, 0, 100, 100) && IsHsv(0x00FF00, 120, 100, 100) && IsHsv(0x0000FF, 240, 100, 100),
          "hsv: red, green, blue");
    Check(IsHsv(0xFF00FF, 300, 100, 100) && IsHsv(0xFFFF00, 60, 100, 100), "hsv: magenta, yellow");
    Check(IsHsv(0x808080, 0, 0, 50) && IsHsv(0, 0, 0, 0) && IsHsv(0xFFFFFF, 0, 0, 100), "hsv: greys - no hue");
    Check(IsHsv(0xFF6B1A, 21, 90, 100), "hsv: VestaHome's orange (colorsys: 21.2, 89.8, 100)");
    Check(IsHsv(0xFF0004, 359, 100, 100), "hsv: red a little blue - 359, not -1");
    Check(IsHsv(0xFCFCFC, 0, 0, 99) && IsHsv(0xC8C7C7, 0, 1, 78), "hsv: rounded - 98.8 to 99, a half up (0.5 %)");
    int worst = 0;   // (every 15th of each channel: there and back within 4 - the hue's degree, the 1 % steps)
    for (int r = 0; r < 256; r += 15)
        for (int g = 0; g < 256; g += 15)
            for (int b = 0; b < 256; b += 15) {
                Hsv c;
                RgbHsv(r << 16 | g << 8 | b, &c);
                unsigned long k = HsvRgb(&c);
                int d[3] = { abs((int)(k >> 16) - r), abs((int)(k >> 8 & 255) - g), abs((int)(k & 255) - b) };
                for (int i = 0; i < 3; i++)
                    worst = d[i] > worst ? d[i] : worst;
            }
    Check(worst <= 4 && worst > 0, "hsv: there and back - within 4 a channel");
}

static bool At(int dx, int dy, int h, int s)
{
    Hsv c = { -1, -1, 37 };
    WheelAt(dx, dy, 150, &c);
    return c.h == h && c.s == s && c.v == 37;
}

static bool Point(int h, int s, int dx, int dy)
{
    Hsv c = { h, s, 100 };
    int x, y;
    WheelPoint(&c, 150, &x, &y);
    return x == dx && y == dy;
}

static void Wheel()
{
    Check(At(150, 0, 0, 100) && At(0, -150, 90, 100) && At(-150, 0, 180, 100) && At(0, 150, 270, 100),
          "wheel: the edge - red right, 90 up, 180 left, 270 down (the brightness kept)");
    Check(At(106, -106, 45, 100) && At(-106, 106, 225, 100), "wheel: the diagonals");
    Check(At(75, 0, 0, 50) && At(0, 0, 0, 0) && At(0, -15, 90, 10), "wheel: the saturation from the middle");
    Check(At(300, 0, 0, 100) && At(0, 400, 270, 100), "wheel: past the edge - the edge's");
    Check(At(150, 3, 359, 100), "wheel: just under red - 359");
    Check(Point(0, 100, 150, 0) && Point(90, 100, 0, -150) && Point(180, 50, -75, 0) && Point(270, 100, 0, 150),
          "point: the edge and half way");
    Check(Point(123, 0, 0, 0), "point: grey in the middle");
    bool back = true;
    for (int h = 0; h < kHues; h += 7)
        for (int s = 10; s <= 100; s += 10) {
            Hsv c = { h, s, 60 };
            int x, y;
            WheelPoint(&c, 150, &x, &y);
            Hsv k = { 0, 0, 60 };
            WheelAt(x, y, 150, &k);
            int dh = abs(k.h - h);
            int tol = s >= 50 ? 1 : 3;   // (a pixel's step near the middle: a few degrees)
            back = back && (dh <= tol || dh >= kHues - tol) && abs(k.s - s) <= 1;
        }
    Check(back, "point: there and back - within a degree (a pixel's near the middle) and a step");
    Check(WheelIn(150, 0, 150, 0) && !WheelIn(151, 0, 150, 0) && WheelIn(161, 0, 150, 12) && !WheelIn(0, -163, 150, 12),
          "in: the edge, a finger's slack");
    Check(WheelIn(106, 106, 150, 0) && !WheelIn(107, 107, 150, 0) && WheelIn(0, 0, 150, 0), "in: the diagonal, the middle");
}

static void Bar()
{
    Check(BarAt(0, 380) == 0 && BarAt(380, 380) == 100 && BarAt(190, 380) == 50 && BarAt(38, 380) == 10,
          "bar: the ends, the middle, a tenth");
    Check(BarAt(-20, 380) == 0 && BarAt(400, 380) == 100, "bar: past the ends - theirs");
    Check(BarAt(2, 380) == 1 && BarAt(1, 380) == 0, "bar: rounded to the nearest");
    Check(BarPoint(0, 380) == 0 && BarPoint(100, 380) == 380 && BarPoint(50, 380) == 190 && BarPoint(1, 380) == 4,
          "bar: the point of a value");
    bool back = true;
    for (int v = 0; v <= kValMax; v++)
        back = back && BarAt(BarPoint(v, 380), 380) == v;
    Check(back, "bar: there and back");
}

static void Hex()
{
    wchar_t s[8];
    ColorHex(0x40C8FF, s, 8);
    Check(!wcscmp(s, L"#40C8FF"), "hex: capitals");
    ColorHex(0x00000A, s, 8);
    Check(!wcscmp(s, L"#00000A"), "hex: the leading zeros");
    wchar_t t[5] = { 1, 1, 1, 1, 1 };
    ColorHex(0xABCDEF, t, 5);
    Check(!wcscmp(t, L"#ABC"), "hex: cut to the room");
}

static void Parse()
{
    Check(ColorParse(L"40C8FF") == 0x40C8FF && ColorParse(L"#40c8ff") == 0x40C8FF, "parse: six digits, a # before");
    Check(ColorParse(L"000000") == 0 && ColorParse(L"09afAF") == 0x09AFAF, "parse: black, every digit's end");
    Check(ColorParse(L"") == -1 && ColorParse(L"#") == -1 && ColorParse(L"40C8F") == -1, "parse: empty, short");
    Check(ColorParse(L"40C8FF0") == -1 && ColorParse(L"40C8FF ") == -1, "parse: more after it");
    Check(ColorParse(L"40C8FG") == -1 && ColorParse(L"/0C8FF") == -1 && ColorParse(L":0C8FF") == -1 &&
          ColorParse(L"@0C8FF") == -1 && ColorParse(L"`0C8FF") == -1 && ColorParse(L"g0C8FF") == -1,
          "parse: the signs either side of the digits");
    wchar_t s[8];
    ColorHex(0xABCDEF, s, 8);
    Check(ColorParse(s) == 0xABCDEF, "parse: its own text back");
}

int main()
{
    ToRgb();
    ToHsv();
    Wheel();
    Bar();
    Hex();
    Parse();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
