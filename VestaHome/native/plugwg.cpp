// plugwg.cpp - see plugwg.h.
#include "plugwg.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

PwKind PwKindOf(const wchar_t* v)
{
    return !wcscmp(v, L"gauge") ? PW_GAUGE : !wcscmp(v, L"chart") ? PW_CHART : PW_TEXT;
}

// One digit 1..most at *p, *p moved past it; false: not that.
static bool Count(const wchar_t** p, int most, int* out)
{
    int n = **p - L'0';
    if (n < 1 || n > most)
        return false;
    *out = n;
    (*p)++;
    return true;
}

bool PwCells(const wchar_t* v, int* w, int* h)
{
    int cw, ch;
    if (!Count(&v, 6, &cw) || (*v != L'x' && *v != L'X'))
        return false;
    v++;
    if (!Count(&v, 4, &ch) || *v)
        return false;
    *w = cw;
    *h = ch;
    return true;
}

bool PwNum(const wchar_t* v, float* out)
{
    wchar_t* end;
    double d = wcstod(v, &end);
    if (end == v || *end)
        return false;
    *out = (float)d;
    return true;
}

// The next number of a list at *p (its comma passed); false: the list's end. *ok: it was a number.
static bool NextPoint(const wchar_t** p, float* v, bool* ok)
{
    while (**p == L' ')
        (*p)++;
    if (!**p)
        return false;
    wchar_t* end;
    double d = wcstod(*p, &end);
    while (*end == L' ')
        end++;
    *ok = end != *p && (*end == L',' || !*end);
    *v = (float)d;
    const wchar_t* comma = wcschr(*p, L',');
    *p = comma ? comma + 1 : *p + wcslen(*p);
    return true;
}

int PwPoints(const wchar_t* v, float* out, int cap)
{
    int total = 0;
    float x;
    bool ok;
    for (const wchar_t* p = v; NextPoint(&p, &x, &ok);)
        total += ok ? 1 : 0;
    int skip = total - cap, n = 0;   // (the oldest left out)
    for (const wchar_t* p = v; NextPoint(&p, &x, &ok);)
        if (ok && skip-- <= 0)
            out[n++] = x;
    return n;
}

bool PwWarned(const PwScale& s, float v)
{
    return (s.hasWarn && v >= s.warn) || (s.hasWarnLow && v <= s.warnLow);
}

static float Share(float v, float lo, float hi)
{
    if (hi <= lo)
        return 0;
    float k = (v - lo) / (hi - lo);
    return k < 0 ? 0 : k > 1 ? 1 : k;
}

float PwGaugeShare(const PwScale& s, float v)
{
    return Share(v, s.hasLo ? s.lo : 0, s.hasHi ? s.hi : 100);
}

static int Min(int a, int b) { return a < b ? a : b; }
static int Max(int a, int b) { return a > b ? a : b; }

int PwChord(int ri, int dy)
{
    int q = ri * ri - dy * dy;
    return q <= 0 ? 0 : 2 * (int)sqrt((double)q);
}

// The arc's sizes: the band 12 px at r 100, 6 at least; the unit 12 px, 6 under the number; min / max 11 px (cap 8)
// beside the band's ends, inside the arc's opening, kPwGap over them the block's bottom.
enum { kBandMin = 6, kUnit = 12, kUnitGap = 6, kLabelCap = 8, kMargin = 8, kBigMax = 64, kBigMin = 12, kRMin = 12 };

void PwRing(int r, PwGauge* g)
{
    g->r = r;
    g->bw = Max(kBandMin, (r * 12 + 50) / 100);
    g->tip = g->bw * 3 / 4;
    g->rt = r - g->tip;
}

// The number (cap height 0.72 of its size) and the unit under it as one block in the middle of the arc; false: either
// wider than the inner circle's chord at its top or bottom, or its bottom past most (from cy).
static bool GaugeFits(PwGauge* g, int ri, int most, int big, int vw, bool unit)
{
    int cap = big * 72 / 100, block = cap + (unit ? kUnitGap + kUnit : 0), top = -block / 2;
    g->big = big;
    g->base = g->cy + top + cap;
    g->ubase = g->base + kUnitGap + kUnit * 3 / 4;
    g->uw = unit ? PwChord(ri, top + block) : 0;   // (its bottom: further from cy than its top)
    return top + block <= most && vw <= Min(PwChord(ri, top), PwChord(ri, top + cap));
}

void PwGaugeLayout(int x, int y, int w, int h, const wchar_t* v, bool unit, PwWidthFn width, void* ctx, PwGauge* g)
{
    int fw = w - 2 * kMargin, fh = h - kPwCaption - kMargin;
    PwRing(fw / 2 - 1, g);
    while (g->r > kRMin && g->r + 1 + g->rt / 2 + g->tip > fh)   // as wide as the card, as high as fits it (the tip
        PwRing(g->r - 1, g);                                        // at the band's ends: under them)
    int r = g->r, end = g->rt / 2;   // end: the band's ends under cy
    g->cx = x + w / 2;
    g->cy = y + kPwCaption + (fh - (r + 1 + end + g->tip)) / 2 + r + 1;
    g->ex = (g->rt - g->bw / 2) * 866 / 1000 - 4;
    g->ly = g->cy + end + kLabelCap / 2;
    int ri = g->rt - (g->bw + 1) / 2 - kPwGap, most = end - kLabelCap / 2 - kPwGap;
    int big = Max(kBigMin, Min(kBigMax, r * 2 / 3));
    while (!GaugeFits(g, ri, most, big, width(ctx, v, big), unit) && big > kBigMin)
        big--;
}

void PwMinMax(const float* p, int n, float* mn, float* mx)
{
    *mn = *mx = p[0];
    for (int i = 1; i < n; i++) {
        *mn = p[i] < *mn ? p[i] : *mn;
        *mx = p[i] > *mx ? p[i] : *mx;
    }
}

void PwRange(const PwScale& s, const float* p, int n, float* lo, float* hi)
{
    float mn = 0, mx = 1;
    if (n > 0)
        PwMinMax(p, n, &mn, &mx);
    float pad = (mx - mn) / 10;
    if (pad <= 0)
        pad = mn != 0 ? (float)fabs(mn) / 10 : 1;
    *lo = s.hasLo ? s.lo : mn - pad;
    *hi = s.hasHi ? s.hi : mx + pad;
    if (*hi > *lo)
        return;
    if (s.hasHi && !s.hasLo)
        *lo = *hi - 1;
    else
        *hi = *lo + 1;
}

int PwY(float v, float lo, float hi, int top, int h)
{
    return top + h - (int)floor(Share(v, lo, hi) * h + 0.5f);
}

bool PwBtnBox(int w, int h, PwBox* b)
{
    bool row = h < kPwRowH;
    b->r = w - (row ? 8 : 12);
    b->l = b->r - kPwBtnW;
    b->b = h - (row ? 8 : 12);
    b->t = row ? 8 : b->b - 44;
    return w >= 2 * kPwBtnW + 16;
}

bool PwBtnTap(int rx, int ry, int w, int h)
{
    PwBox b;
    if (!PwBtnBox(w, h, &b) || rx < b.l - 8 || rx >= w || ry >= h)
        return false;
    return h < kPwRowH ? ry >= 0 : ry >= b.t - 8;
}

bool PwImageTap(int rx, int ry, int iw, int ih, int* x, int* y)
{
    *x = rx - kPwImX;
    *y = ry - kPwImY;
    return *x >= 0 && *y >= 0 && *x < iw && *y < ih;
}

void PwImageSize(int w, int h, int* iw, int* ih)
{
    *iw = w - 2 * kPwImX < 16 ? 16 : w - 2 * kPwImX;
    *ih = h - kPwImY - kPwImX < 16 ? 16 : h - kPwImY - kPwImX;
}

void PwNumText(float v, wchar_t* out, int cap)
{
    long t = (long)floor(v * 10 + 0.5f), a = t < 0 ? -t : t;   // tenths
    if (a % 10)
        _snwprintf(out, cap, L"%s%ld,%ld", t < 0 ? L"-" : L"", a / 10, a % 10);
    else
        _snwprintf(out, cap, L"%ld", t / 10);
    out[cap - 1] = 0;
}

void PwSpanText(int s, wchar_t* out, int cap)
{
    int h = s / 3600, m = s % 3600 / 60;
    if (s <= 0)
        out[0] = 0;
    else if (s < 60)
        _snwprintf(out, cap, L"%d с", s);
    else if (!h)
        _snwprintf(out, cap, L"%d мин", m);
    else if (!m)
        _snwprintf(out, cap, L"%d ч", h);
    else
        _snwprintf(out, cap, L"%d ч %d мин", h, m);
    out[cap - 1] = 0;
}
