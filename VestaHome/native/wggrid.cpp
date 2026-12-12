// wggrid.cpp - see wggrid.h.
#include "wggrid.h"
#include "wglayout.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

bool WgOnGrid(const WgBox& b)
{
    return b.page >= 0 && b.col >= 0 && b.row >= 0 && b.w >= 1 && b.h >= 1 && b.col + b.w <= kGridCols &&
           b.row + b.h <= kGridRows;
}

bool WgOverlap(const WgBox& a, const WgBox& b)
{
    return a.page >= 0 && a.page == b.page && a.col < b.col + b.w && b.col < a.col + a.w && a.row < b.row + b.h &&
           b.row < a.row + a.h;
}

bool WgFree(const WgBox* all, int n, int skip, const WgBox& b)
{
    if (!WgOnGrid(b))
        return false;
    for (int i = 0; i < n; i++)
        if (i != skip && WgOverlap(all[i], b))
            return false;
    return true;
}

bool WgFirstFree(const WgBox* all, int n, int skip, int w, int h, int from, int maxPages, WgBox* out)
{
    for (int k = 0; k < maxPages * kGridCols * kGridRows; k++) {
        int cell = k % (kGridCols * kGridRows);
        WgBox b = { (from + k / (kGridCols * kGridRows)) % maxPages, cell % kGridCols, cell / kGridCols, w, h };
        if (WgFree(all, n, skip, b)) {
            *out = b;
            return true;
        }
    }
    return false;
}

static bool Take(WgBox* all, int n, int i, const WgBox& b)
{
    if (!WgFree(all, n, i, b))
        return false;
    all[i] = b;
    return true;
}

bool WgMoveTo(WgBox* all, int n, int i, int page, int col, int row)
{
    WgBox b = { page, col, row, all[i].w, all[i].h };
    return Take(all, n, i, b);
}

static int Clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

bool WgResize(WgBox* all, int n, int i, int w, int h, int minW, int minH)
{
    WgBox b = all[i];
    b.w = Clamp(w, minW, kGridCols - b.col);
    b.h = Clamp(h, minH, kGridRows - b.row);
    return Take(all, n, i, b);
}

int WgPagesUsed(const WgBox* all, int n)
{
    int pages = 1;
    for (int i = 0; i < n; i++)
        if (all[i].page + 1 > pages)
            pages = all[i].page + 1;
    return pages;
}

// all[i] grown to its minimum keeps its place when good (on the pages, crossing none before it); else WG_NEED
static void KeepIfGood(WgBox* all, int i, int minW, int minH, int maxPages)
{
    WgBox& b = all[i];
    b.w = b.w < minW ? minW : b.w;
    b.h = b.h < minH ? minH : b.h;
    b.page = b.page < maxPages && WgFree(all, i, -1, b) ? b.page : WG_NEED;
}

void WgSettle(WgBox* all, int n, const int* minW, const int* minH, int maxPages)
{
    for (int i = 0; i < n; i++)   // the good ones keep their places
        if (all[i].page != WG_OFF)
            KeepIfGood(all, i, minW[i], minH[i], maxPages);
    for (int i = 0; i < n; i++)   // the rest: the first free place
        if (all[i].page == WG_NEED && !WgFirstFree(all, n, i, all[i].w, all[i].h, 0, maxPages, &all[i]))
            all[i].page = WG_OFF;
}

void WgFromShapes(const int* shapes, int n, int maxPages, WgBox* out)
{
    enum { kMax = 64 };
    WgCell at[kMax];
    n = n > kMax ? kMax : n;
    WgPlaceAll(shapes, n, maxPages, at);
    for (int i = 0; i < n; i++) {
        WgBox b = { at[i].page < 0 ? WG_OFF : at[i].page, at[i].cell % 3 * 2, at[i].cell / 3 * 2,
                    shapes[i] == WS_WIDE || shapes[i] == WS_BIG ? 4 : 2,
                    shapes[i] == WS_TALL || shapes[i] == WS_BIG ? 4 : 2 };
        out[i] = b;
    }
}

// A number at *p (a sign allowed), then the character sep (0: none); false: not there.
static bool Num(const wchar_t** p, int* v, wchar_t sep)
{
    wchar_t* end;
    long x = wcstol(*p, &end, 10);
    if (end == *p || *end != sep)
        return false;
    *v = (int)x;
    *p = sep ? end + 1 : end;
    return true;
}

// "page.col.row.WxH" of n characters at s; false: not that.
static bool BoxOf(const wchar_t* s, int n, WgBox* b)
{
    wchar_t num[48];
    if (n <= 0 || n >= 48)
        return false;
    wcsncpy(num, s, n);
    num[n] = 0;
    const wchar_t* p = num;
    return Num(&p, &b->page, L'.') && Num(&p, &b->col, L'.') && Num(&p, &b->row, L'.') && Num(&p, &b->w, L'x') &&
           Num(&p, &b->h, 0);
}

const wchar_t* WgItemNext(const wchar_t* v, wchar_t* key, int cap, WgBox* b, bool* ok)
{
    while (*v == L' ' || *v == L',')
        v++;
    if (!*v)
        return NULL;
    const wchar_t* e = v + wcscspn(v, L",");
    const wchar_t* at = e;
    while (at > v && *at != L'@')
        at--;
    bool place = *at == L'@';
    int kl = (int)((place ? at : e) - v);
    kl = kl < cap - 1 ? kl : cap - 1;
    wcsncpy(key, v, kl);
    key[kl] = 0;
    *ok = place && BoxOf(at + 1, (int)(e - at - 1), b);
    return e;
}

void WgItemText(const wchar_t* key, const WgBox& b, wchar_t* out, int cap)
{
    _snwprintf(out, cap, L"%s@%d.%d.%d.%dx%d", key, b.page, b.col, b.row, b.w, b.h);
    out[cap - 1] = 0;
}

void WgGridAppend(wchar_t* out, int cap, const wchar_t* key, const WgBox& b)
{
    wchar_t item[64];
    WgItemText(key, b, item, 64);
    if ((int)(wcslen(out) + wcslen(item) + 2) > cap)
        return;
    if (out[0])
        wcscat(out, L",");
    wcscat(out, item);
}

// Each good item of a home.grid text to fn (its key, its place) until fn says false: true - it did.
typedef bool (*WgItemFn)(const wchar_t* key, const WgBox& b, void* ctx);
static bool GridEach(const wchar_t* grid, WgItemFn fn, void* ctx)
{
    wchar_t k[40];
    WgBox t;
    bool ok;
    for (const wchar_t* v = WgItemNext(grid, k, 40, &t, &ok); v; v = WgItemNext(v, k, 40, &t, &ok))
        if (ok && !fn(k, t, ctx))
            return true;
    return false;
}

struct KeepCtx { bool (*known)(const wchar_t* key); wchar_t* out; int cap; };

static bool KeepOne(const wchar_t* key, const WgBox& b, void* ctx)
{
    KeepCtx* c = (KeepCtx*)ctx;
    if (!c->known(key))
        WgGridAppend(c->out, c->cap, key, b);
    return true;
}

void WgGridKeep(const wchar_t* old, bool (*known)(const wchar_t* key), wchar_t* out, int cap)
{
    KeepCtx c = { known, out, cap };
    GridEach(old, KeepOne, &c);
}

struct FindCtx { const wchar_t* key; WgBox* b; };

static bool FindOne(const wchar_t* key, const WgBox& b, void* ctx)   // false: this one (the search stops)
{
    FindCtx* c = (FindCtx*)ctx;
    if (wcscmp(key, c->key))
        return true;
    *c->b = b;
    return false;
}

bool WgGridFind(const wchar_t* grid, const wchar_t* key, WgBox* b)
{
    FindCtx c = { key, b };
    return GridEach(grid, FindOne, &c);
}

int WgEdge(int i, int origin, int span, int count, int gap)
{
    return origin + (2 * i * (span + gap) + count) / (2 * count);
}

int WgEdgeAt(int p, int origin, int span, int count, int gap)
{
    int k = (2 * (p - origin) * count + (span + gap)) / (2 * (span + gap));
    return Clamp(k, 0, count);
}
