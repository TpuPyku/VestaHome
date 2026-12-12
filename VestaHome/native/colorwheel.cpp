// colorwheel.cpp - the accent of one's own: the wheel, the bar, the colour's text (colorwheel.h)
#include "colorwheel.h"
#include <math.h>
#include <stdio.h>

static const double kPi = 3.14159265358979;

static int Round(double x)
{
    return (int)floor(x + 0.5);
}

// Each sector's (60 degrees) channels from the four levels: 0 the value, 1 rising, 2 the lowest, 3 falling
static const char kOrder[6][3] = { { 0, 1, 2 }, { 3, 0, 2 }, { 2, 0, 1 }, { 2, 3, 0 }, { 1, 2, 0 }, { 0, 2, 3 } };

unsigned long HsvRgb(const Hsv* c)
{
    int f = c->h % 60, k[4];   // (the levels in 6000ths of the value)
    k[0] = 6000;
    k[1] = 6000 - c->s * (60 - f);
    k[2] = 6000 - c->s * 60;
    k[3] = 6000 - c->s * f;
    unsigned long rgb = 0;
    for (int i = 0; i < 3; i++)
        rgb = rgb << 8 | (unsigned long)((c->v * 255 * k[kOrder[c->h / 60][i]] + 300000) / 600000);
    return rgb;
}

static int Hue(int r, int g, int b, int mx, int d)   // (d > 0) the hue rounded, 0..359
{
    int num = mx == r ? g - b + 6 * d : mx == g ? b - r + 2 * d : r - g + 4 * d;   // (sixths of the round, in d)
    return (120 * num + d) / (2 * d) % kHues;
}

void RgbHsv(unsigned long rgb, Hsv* c)
{
    int r = (int)(rgb >> 16 & 255), g = (int)(rgb >> 8 & 255), b = (int)(rgb & 255);
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b), d = mx - mn;
    c->v = (mx * 100 + 127) / 255;
    c->s = mx ? (d * 100 + mx / 2) / mx : 0;
    c->h = d ? Hue(r, g, b, mx, d) : 0;
}

bool WheelIn(int dx, int dy, int r, int slack)
{
    return dx * dx + dy * dy <= (r + slack) * (r + slack);
}

void WheelAt(int dx, int dy, int r, Hsv* c)
{
    int h = Round(atan2((double)-dy, (double)dx) * 180 / kPi);
    int s = Round(sqrt((double)dx * dx + (double)dy * dy) * 100 / r);
    c->h = (h + kHues) % kHues;
    c->s = s < kSatMax ? s : kSatMax;
}

void WheelPoint(const Hsv* c, int r, int* dx, int* dy)
{
    double a = c->h * kPi / 180, d = c->s * r / 100.0;
    *dx = Round(d * cos(a));
    *dy = Round(-d * sin(a));
}

int BarAt(int x, int len)
{
    x = x < 0 ? 0 : x > len ? len : x;
    return (x * 200 + len) / (2 * len);
}

int BarPoint(int v, int len)
{
    return (v * len * 2 + kValMax) / (2 * kValMax);
}

void ColorHex(unsigned long rgb, wchar_t* out, int cap)
{
    _snwprintf(out, cap, L"#%06lX", rgb);
    out[cap - 1] = 0;
}

static int HexDigit(wchar_t c)   // -1 not one
{
    return c >= L'0' && c <= L'9' ? c - L'0' : c >= L'A' && c <= L'F' ? c - L'A' + 10
         : c >= L'a' && c <= L'f' ? c - L'a' + 10 : -1;
}

long ColorParse(const wchar_t* s)
{
    if (*s == L'#')
        s++;
    long v = 0;
    for (int i = 0; i < 6; i++) {
        int d = HexDigit(s[i]);
        if (d < 0)
            return -1;
        v = v << 4 | d;
    }
    return s[6] ? -1 : v;
}
