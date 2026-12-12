// test_wggrid.cpp - the main screen's free grid (wggrid.cpp) on the PC (test_wggrid.bat).
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "wggrid.h"
#include "wglayout.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static WgBox B(int page, int col, int row, int w, int h)
{
    WgBox b = { page, col, row, w, h };
    return b;
}

static bool Is(const WgBox& b, int page, int col, int row, int w, int h)
{
    return b.page == page && b.col == col && b.row == row && b.w == w && b.h == h;
}

static void TestOnGrid()
{
    Check(WgOnGrid(B(0, 0, 0, 6, 4)), "the whole page is on the grid");
    Check(WgOnGrid(B(5, 5, 3, 1, 1)), "the last cell of a page");
    Check(!WgOnGrid(B(-1, 0, 0, 1, 1)), "no page: off");
    Check(!WgOnGrid(B(0, -1, 0, 1, 1)) && !WgOnGrid(B(0, 0, -1, 1, 1)), "before the first column / row: off");
    Check(!WgOnGrid(B(0, 5, 0, 2, 1)) && !WgOnGrid(B(0, 0, 3, 1, 2)), "past the last column / row: off");
    Check(!WgOnGrid(B(0, 0, 0, 0, 1)) && !WgOnGrid(B(0, 0, 0, 1, 0)), "no width / height: off");
}

static void TestOverlap()
{
    Check(WgOverlap(B(0, 0, 0, 2, 2), B(0, 1, 1, 2, 2)), "a cell in common");
    Check(!WgOverlap(B(0, 0, 0, 2, 2), B(0, 2, 0, 2, 2)), "side by side: none");
    Check(!WgOverlap(B(0, 0, 0, 2, 2), B(0, 0, 2, 2, 2)), "one under the other: none");
    Check(!WgOverlap(B(0, 2, 0, 2, 2), B(0, 0, 0, 2, 2)), "the other side: none");
    Check(!WgOverlap(B(0, 0, 2, 2, 2), B(0, 0, 0, 2, 2)), "above: none");
    Check(!WgOverlap(B(0, 0, 0, 2, 2), B(1, 0, 0, 2, 2)), "another page: none");
    Check(!WgOverlap(B(WG_OFF, 0, 0, 2, 2), B(WG_OFF, 0, 0, 2, 2)), "off the grid: none");
    Check(WgOverlap(B(0, 0, 0, 6, 4), B(0, 5, 3, 1, 1)), "inside: in common");
}

static void TestFree()
{
    WgBox all[3] = { B(0, 0, 0, 2, 2), B(0, 4, 0, 2, 1), B(WG_OFF, 2, 0, 2, 2) };
    Check(WgFree(all, 3, -1, B(0, 2, 0, 2, 2)), "the free middle (an off one there does not count)");
    Check(!WgFree(all, 3, -1, B(0, 1, 0, 2, 2)), "over the first: taken");
    Check(WgFree(all, 3, 0, B(0, 1, 0, 2, 2)), "over itself: free (it is the one moving)");
    Check(!WgFree(all, 3, -1, B(0, 5, 0, 2, 1)), "past the grid's end: no");
}

static void TestFirstFree()
{
    WgBox all[2] = { B(0, 0, 0, 2, 2), B(0, 4, 0, 2, 1) }, out;
    Check(WgFirstFree(all, 2, -1, 2, 2, 0, 3, &out) && Is(out, 0, 2, 0, 2, 2), "2 x 2: right of the first");
    Check(WgFirstFree(all, 2, -1, 3, 1, 0, 3, &out) && Is(out, 0, 2, 1, 3, 1), "3 x 1: the row under the weather");
    Check(WgFirstFree(all, 2, -1, 1, 1, 1, 3, &out) && Is(out, 1, 0, 0, 1, 1), "from page 2: its first cell");
    WgBox full[1] = { B(0, 0, 0, 6, 4) };
    Check(WgFirstFree(full, 1, -1, 1, 1, 0, 2, &out) && Is(out, 1, 0, 0, 1, 1), "a full page: the next one");
    Check(WgFirstFree(full, 1, -1, 1, 1, 1, 2, &out) && Is(out, 1, 0, 0, 1, 1), "from the last page");
    WgBox two[2] = { B(0, 0, 0, 6, 4), B(1, 0, 0, 6, 4) };
    Check(!WgFirstFree(two, 2, -1, 1, 1, 0, 2, &out), "all pages full: none");
    Check(WgFirstFree(two, 2, 1, 6, 4, 1, 2, &out) && Is(out, 1, 0, 0, 6, 4), "skipping itself: its own place");
    WgBox later[1] = { B(1, 0, 0, 6, 4) };
    Check(WgFirstFree(later, 1, -1, 2, 2, 1, 3, &out) && Is(out, 2, 0, 0, 2, 2), "from a full page: the one after");
    Check(WgFirstFree(two, 2, -1, 1, 1, 1, 3, &out) && Is(out, 2, 0, 0, 1, 1), "round from the page asked");
    WgBox wrap[1] = { B(2, 0, 0, 6, 4) };
    Check(WgFirstFree(wrap, 1, -1, 1, 1, 2, 3, &out) && Is(out, 0, 0, 0, 1, 1), "past the last: round to the first");
    Check(!WgFirstFree(all, 2, -1, 7, 1, 0, 3, &out) && !WgFirstFree(all, 2, -1, 1, 5, 0, 3, &out),
          "bigger than a page: none");
}

static void TestMoveResize()
{
    WgBox all[2] = { B(0, 0, 0, 2, 2), B(0, 4, 0, 2, 1) };
    Check(WgMoveTo(all, 2, 1, 0, 2, 0) && Is(all[1], 0, 2, 0, 2, 1), "moved to the free middle");
    Check(!WgMoveTo(all, 2, 1, 0, 1, 0) && Is(all[1], 0, 2, 0, 2, 1), "over the other: stays");
    Check(!WgMoveTo(all, 2, 1, 0, 5, 0) && Is(all[1], 0, 2, 0, 2, 1), "past the end: stays");
    Check(WgMoveTo(all, 2, 1, 2, 0, 0) && Is(all[1], 2, 0, 0, 2, 1), "to another page");
    Check(WgResize(all, 2, 0, 3, 4, 1, 1) && Is(all[0], 0, 0, 0, 3, 4), "bigger where free");
    Check(WgResize(all, 2, 0, 1, 1, 2, 2) && Is(all[0], 0, 0, 0, 2, 2), "not below its minimum");
    Check(WgResize(all, 2, 0, 9, 9, 1, 1) && Is(all[0], 0, 0, 0, 6, 4), "cut at the grid's end");
    WgBox two[2] = { B(0, 0, 0, 2, 2), B(0, 2, 0, 2, 2) };
    Check(!WgResize(two, 2, 0, 3, 2, 1, 1) && Is(two[0], 0, 0, 0, 2, 2), "over a neighbour: unchanged");
    WgBox right[1] = { B(0, 4, 2, 1, 1) };
    Check(WgResize(right, 1, 0, 5, 5, 1, 1) && Is(right[0], 0, 4, 2, 2, 2), "cut at the end from its own place");
    WgBox off[1] = { B(WG_OFF, 0, 0, 2, 2) };
    Check(!WgResize(off, 1, 0, 3, 3, 1, 1) && Is(off[0], WG_OFF, 0, 0, 2, 2), "off the grid: nothing to resize");
}

static void TestPages()
{
    WgBox all[3] = { B(0, 0, 0, 2, 2), B(2, 0, 0, 1, 1), B(WG_OFF, 0, 0, 1, 1) };
    Check(WgPagesUsed(all, 3) == 3, "the last page used + 1");
    Check(WgPagesUsed(all, 0) == 1, "none: one page");
    WgBox first[2] = { B(4, 0, 0, 1, 1), B(1, 0, 0, 1, 1) };
    Check(WgPagesUsed(first, 2) == 5, "the first one's page counts too");
    WgBox off[1] = { B(WG_OFF, 0, 0, 1, 1) };
    Check(WgPagesUsed(off, 1) == 1, "only off ones: one page");
}

static void TestSettle()
{
    int mw[5] = { 2, 1, 1, 2, 1 }, mh[5] = { 2, 1, 1, 2, 1 };
    WgBox all[5] = { B(0, 0, 0, 2, 2), B(0, 1, 1, 1, 1), B(WG_OFF, 0, 0, 1, 1), B(0, 4, 0, 1, 1), B(WG_NEED, 0, 0, 2, 1) };
    WgSettle(all, 5, mw, mh, 3);
    Check(Is(all[0], 0, 0, 0, 2, 2), "a good one stays");
    Check(Is(all[1], 0, 2, 0, 1, 1), "over an earlier one: the first free place");
    Check(all[2].page == WG_OFF, "off stays off");
    Check(Is(all[3], 0, 4, 0, 2, 2), "below its minimum: grown where it is");
    Check(Is(all[4], 0, 2, 1, 2, 1), "to be placed: the first free place after the good ones");
    WgBox bad[2] = { B(0, 5, 0, 2, 1), B(7, 0, 0, 1, 1) };
    int one[2] = { 1, 1 };
    WgSettle(bad, 2, one, one, 3);
    Check(Is(bad[0], 0, 0, 0, 2, 1), "off the grid's end: the first free place");
    Check(Is(bad[1], 0, 2, 0, 1, 1), "a page past the last: the first free place");
    WgBox kept[2] = { B(0, 2, 0, 1, 1), B(0, 0, 0, 3, 1) };
    WgSettle(kept, 2, one, one, 3);
    Check(Is(kept[0], 0, 2, 0, 1, 1) && Is(kept[1], 0, 3, 0, 3, 1), "the earlier keeps its place, the later moves");
    WgBox edge[1] = { B(3, 0, 0, 1, 1) };
    WgSettle(edge, 1, one, one, 3);
    Check(Is(edge[0], 0, 0, 0, 1, 1), "the page just past the last: moved");
    WgBox three[3] = { B(0, 0, 0, 1, 1), B(0, 2, 0, 1, 1), B(0, 2, 0, 1, 1) };
    int ones[3] = { 1, 1, 1 };
    WgSettle(three, 3, ones, ones, 1);
    Check(Is(three[1], 0, 2, 0, 1, 1) && Is(three[2], 0, 1, 0, 1, 1), "over the second one: moved too");
    WgBox full[2] = { B(0, 0, 0, 6, 4), B(WG_NEED, 0, 0, 1, 1) };
    WgSettle(full, 2, one, one, 1);
    Check(full[1].page == WG_OFF, "no room: off");
    WgBox big[1] = { B(WG_NEED, 0, 0, 1, 1) };
    int six[1] = { 6 }, four[1] = { 4 };
    WgSettle(big, 1, six, four, 1);
    Check(Is(big[0], 0, 0, 0, 6, 4), "to be placed at its minimum");
}

static void TestFromShapes()
{   // the old 3 x 2 pages: each cell 2 x 2 of the new grid, the same places
    int s[6] = { WS_BIG, WS_TALL, WS_HIDDEN, WS_ONE, WS_WIDE, WS_ONE };
    WgBox out[6];
    WgFromShapes(s, 6, 6, out);
    Check(Is(out[0], 0, 0, 0, 4, 4), "big: the page's left 4 x 4");
    Check(Is(out[1], 0, 4, 0, 2, 4), "tall: the right column 2 x 4");
    Check(out[2].page == WG_OFF, "hidden: off");
    Check(Is(out[3], 1, 0, 0, 2, 2), "single: 2 x 2 on the next page");
    Check(Is(out[4], 1, 2, 0, 4, 2), "wide: 4 x 2 beside it");
    Check(Is(out[5], 1, 0, 2, 2, 2), "single: the second row");
    int none[1] = { WS_BIG };
    WgFromShapes(none, 1, 0, out);
    Check(out[0].page == WG_OFF, "no pages: off");
}

static void TestItems()
{
    wchar_t key[40];
    WgBox b;
    bool ok;
    const wchar_t* v = L"speed@0.0.0.2x2, p:OSMapsCE.map@1.2.1.4x3,bad@x,u.probki@0.5.3.1x1";
    v = WgItemNext(v, key, 40, &b, &ok);
    Check(v && ok && !wcscmp(key, L"speed") && Is(b, 0, 0, 0, 2, 2), "the first item");
    v = WgItemNext(v, key, 40, &b, &ok);
    Check(v && ok && !wcscmp(key, L"p:OSMapsCE.map") && Is(b, 1, 2, 1, 4, 3), "an add-on's key with ':' and '.'");
    v = WgItemNext(v, key, 40, &b, &ok);
    Check(v && !ok, "a broken item: read past, not good");
    v = WgItemNext(v, key, 40, &b, &ok);
    Check(v && ok && !wcscmp(key, L"u.probki") && Is(b, 0, 5, 3, 1, 1), "the last item");
    Check(WgItemNext(v, key, 40, &b, &ok) == NULL, "the end");
    Check(WgItemNext(L"", key, 40, &b, &ok) == NULL && WgItemNext(L" , ", key, 40, &b, &ok) == NULL, "empty: the end");
    v = WgItemNext(L"noplace", key, 40, &b, &ok);
    Check(v && !ok && !wcscmp(key, L"noplace"), "no '@': not good");
    v = WgItemNext(L"a@1.2.3", key, 40, &b, &ok);
    Check(v && !ok, "no size: not good");
    v = WgItemNext(L"a@1.2.3.4", key, 40, &b, &ok);
    Check(v && !ok, "no 'x': not good");
    v = WgItemNext(L"a@1.2.3.4x", key, 40, &b, &ok);
    Check(v && !ok, "no height: not good");
    v = WgItemNext(L"a@1.2.3.4x5q", key, 40, &b, &ok);
    Check(v && !ok, "a tail after it: not good");
    v = WgItemNext(L"abcdefgh@0.0.0.1x1", key, 4, &b, &ok);
    Check(v && ok && !wcscmp(key, L"abc"), "the key cut to its room");
    v = WgItemNext(L"abcd@0.0.0.1x1", key, 4, &b, &ok);
    Check(v && ok && !wcscmp(key, L"abc"), "a key one past its room: cut too");
    v = WgItemNext(L"a@", key, 40, &b, &ok);
    Check(v && !ok, "an empty place: not good");
    v = WgItemNext(L"a@0000000000000000000000000000000000000000.0.0.1x1", key, 40, &b, &ok);
    Check(v && !ok, "a place of 48 characters: too long");
    v = WgItemNext(L"a@000000000000000000000000000000000000000.0.0.1x1", key, 40, &b, &ok);
    Check(v && ok && b.w == 1, "47: read");
    v = WgItemNext(L"a@-1.0.0.1x1", key, 4, &b, &ok);
    Check(v && ok && b.page == -1, "a sign read");
    wchar_t t[64];
    WgItemText(L"u.probki", B(2, 5, 3, 1, 1), t, 64);
    Check(!wcscmp(t, L"u.probki@2.5.3.1x1"), "the text of an item");
    WgItemText(L"u.probki", B(2, 5, 3, 1, 1), t, 8);
    Check(wcslen(t) == 7, "the text cut to its room");
}

static void TestPixels()
{   // the mockup's grid: 16..784 x 64..396, gaps 8
    Check(WgEdge(0, 16, 768, 6, 8) == 16 && WgEdge(6, 16, 768, 6, 8) == 792, "the columns' ends");
    Check(WgEdge(1, 16, 768, 6, 8) == 145 && WgEdge(3, 16, 768, 6, 8) == 404, "the columns between (rounded)");
    Check(WgEdge(2, 64, 332, 4, 8) == 234 && WgEdge(4, 64, 332, 4, 8) == 404, "the rows");
    Check(WgEdgeAt(16, 16, 768, 6, 8) == 0 && WgEdgeAt(80, 16, 768, 6, 8) == 0, "nearest the first column's start");
    Check(WgEdgeAt(81, 16, 768, 6, 8) == 1 && WgEdgeAt(720, 16, 768, 6, 8) == 5, "nearest the next ones'");
    Check(WgEdgeAt(783, 16, 768, 6, 8) == 6, "nearest the end");
    Check(WgEdgeAt(-50, 16, 768, 6, 8) == 0 && WgEdgeAt(900, 16, 768, 6, 8) == 6, "outside: the nearest end");
}

static bool KnownNow(const wchar_t* key)   // the widgets known now in TestKeep
{
    return !wcscmp(key, L"speed") || !wcscmp(key, L"media");
}

// home.grid saved: the places known now, then the old text's items of widgets not known now (an add-on not come yet,
// a card's widget) - kept for when they come
static void TestFind()
{
    WgBox b = B(9, 9, 9, 9, 9);
    const wchar_t* grid = L"speed@0.0.0.2x2,bad@x,p:Trip.s.rpm@0.5.3.1x1";
    Check(WgGridFind(grid, L"p:Trip.s.rpm", &b) && Is(b, 0, 5, 3, 1, 1), "an add-on's place found");
    Check(WgGridFind(grid, L"speed", &b) && Is(b, 0, 0, 0, 2, 2), "the first one's");
    b = B(9, 9, 9, 9, 9);
    Check(!WgGridFind(grid, L"bad", &b) && !WgGridFind(grid, L"spee", &b) && Is(b, 9, 9, 9, 9, 9),
          "a broken item's, a part of a key: not found, unchanged");
    Check(!WgGridFind(L"", L"speed", &b), "nothing: not found");
}

static void TestKeep()
{
    wchar_t out[80] = L"";
    WgGridAppend(out, 80, L"speed", B(0, 0, 0, 2, 2));
    WgGridAppend(out, 80, L"media", B(1, 2, 0, 4, 4));
    Check(!wcscmp(out, L"speed@0.0.0.2x2,media@1.2.0.4x4"), "the places, a comma between");
    WgGridKeep(L"speed@3.0.0.1x1,p:Trip.s.rpm@0.5.3.1x1,bad@x,u.fuel@2.0.0.2x2", KnownNow, out, 80);
    Check(!wcscmp(out, L"speed@0.0.0.2x2,media@1.2.0.4x4,p:Trip.s.rpm@0.5.3.1x1,u.fuel@2.0.0.2x2"),
          "the unknown ones kept, the known one's old place and a broken item not");
    wchar_t small[24] = L"";
    WgGridAppend(small, 24, L"speed", B(0, 0, 0, 2, 2));
    WgGridAppend(small, 24, L"media", B(1, 2, 0, 4, 4));
    Check(!wcscmp(small, L"speed@0.0.0.2x2"), "no room for an item: left out whole");
    wchar_t just[32] = L"";
    WgGridAppend(just, 32, L"speed", B(0, 0, 0, 2, 2));
    WgGridAppend(just, 32, L"media", B(1, 2, 0, 4, 4));
    Check(!wcscmp(just, L"speed@0.0.0.2x2,media@1.2.0.4x4"), "the room just enough (the comma, the zero): in");
    wchar_t less[31] = L"";
    WgGridAppend(less, 31, L"speed", B(0, 0, 0, 2, 2));
    WgGridAppend(less, 31, L"media", B(1, 2, 0, 4, 4));
    Check(!wcscmp(less, L"speed@0.0.0.2x2"), "one short of it: left out");
    wchar_t none[40] = L"";
    WgGridKeep(L"p:A.b@0.0.0.1x1", KnownNow, none, 40);
    Check(!wcscmp(none, L"p:A.b@0.0.0.1x1"), "into an empty text: no comma first");
    WgGridKeep(L"", KnownNow, none, 40);
    Check(!wcscmp(none, L"p:A.b@0.0.0.1x1"), "nothing old: nothing added");
}

int main()
{
    TestKeep();
    TestFind();
    TestOnGrid();
    TestOverlap();
    TestFree();
    TestFirstFree();
    TestMoveResize();
    TestPages();
    TestSettle();
    TestFromShapes();
    TestItems();
    TestPixels();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
