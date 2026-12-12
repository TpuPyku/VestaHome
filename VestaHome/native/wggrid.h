// wggrid.cpp - the main screen's widgets on a free grid (the user 2026-12-11, the Dusk theme's mockup): a page is 6 x 4
// cells, each widget shown has its page, column, row, width and height in cells. Its place checked, the first free one
// found, a move and a resize; the old layout (wglayout.h: 3 x 2 pages of shapes) taken over; the ini's items
// "key@page.col.row.WxH"; the cells' pixels. Tested by test_wggrid.
#pragma once

enum { kGridCols = 6, kGridRows = 4 };
enum { WG_OFF = -1, WG_NEED = -2 };   // a box's page: not on the grid (hidden, no room) / to be placed (WgSettle)

struct WgBox { int page, col, row, w, h; };

bool WgOnGrid(const WgBox& b);                    // a page, inside its 6 x 4
bool WgOverlap(const WgBox& a, const WgBox& b);   // on one page, a cell in common
// b on the grid crossing none of all[0..n) on the grid (skip: the one being moved, -1 none)
bool WgFree(const WgBox* all, int n, int skip, const WgBox& b);
// The first free place of w x h: page from, then the next ones (round to the first), row by row; false: none.
bool WgFirstFree(const WgBox* all, int n, int skip, int w, int h, int from, int maxPages, WgBox* out);
// all[i] to that place, its size kept / to w x h (at least minW x minH, cut at the grid's end): false - unchanged
bool WgMoveTo(WgBox* all, int n, int i, int page, int col, int row);
bool WgResize(WgBox* all, int n, int i, int w, int h, int minW, int minH);
int  WgPagesUsed(const WgBox* all, int n);   // the last page with a widget + 1, at least 1
// Every box made good, in their order: WG_OFF stays off; one off the grid, below its minimum or over an earlier one
// (and every WG_NEED) goes to the first free place; no room - WG_OFF. min: minW[i], minH[i].
void WgSettle(WgBox* all, int n, const int* minW, const int* minH, int maxPages);
// The old layout (wglayout.h: shapes in their order, WS_HIDDEN off) as boxes: each old cell is 2 x 2 of the new.
void WgFromShapes(const int* shapes, int n, int maxPages, WgBox* out);

// The ini's "key@page.col.row.WxH,...": the next item from v (key cut to cap); NULL at the end. *ok: it read well.
const wchar_t* WgItemNext(const wchar_t* v, wchar_t* key, int cap, WgBox* b, bool* ok);
void WgItemText(const wchar_t* key, const WgBox& b, wchar_t* out, int cap);
// home.grid made: an item appended to out (a comma between; no room - left out whole); the items of old whose widget
// is not known now (an add-on not connected yet, a card's widget) appended after them - their places kept.
void WgGridAppend(wchar_t* out, int cap, const wchar_t* key, const WgBox& b);
void WgGridKeep(const wchar_t* old, bool (*known)(const wchar_t* key), wchar_t* out, int cap);
bool WgGridFind(const wchar_t* grid, const wchar_t* key, WgBox* b);   // a widget's place in it; false: none (b as it was)

// The pixels: where cell i of count starts in a span from origin with gaps between (i = count: the span's end + gap);
// the edge a point is nearest to (0..count: a cell's start, count the end).
int WgEdge(int i, int origin, int span, int count, int gap);
int WgEdgeAt(int p, int origin, int span, int count, int gap);
