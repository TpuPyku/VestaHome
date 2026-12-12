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

// A whole number 1..most at *p, *p moved past it; false: not that.
static bool Count(const wchar_t** p, int most, int* out)
{
    if (**p < L'1' || **p > L'9')
        return false;
    wchar_t* end;
    long n = wcstol(*p, &end, 10);
    if (n > most)
        return false;
    *out = (int)n;
    *p = end;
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
    int skip = total > cap ? total - cap : 0, n = 0;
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
