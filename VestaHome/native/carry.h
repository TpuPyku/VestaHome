// carry.h - something carried by the finger on a screen of pages (the user 2026-12-29): a widget being arranged, a
// shortcut of "Приложения". Held at the screen's edge it turns the page; a shortcut's place under the finger; an item
// moved in its list. Pure, tested by test_carry.
#pragma once
#include <stddef.h>

enum { kEdgeZone = 40, kEdgeFirstMs = 450, kEdgeNextMs = 900 };

// The finger at an edge: dir -1 / 1 (0 none), since when; out: it was taken, or has been since, off the edges (a
// thing taken right at the edge does not turn the page at once).
struct EdgeTurn { int dir; unsigned long due; bool out; };

void EdgeTurnStart(EdgeTurn* e, int x, int lo, int hi);   // x: where it was taken
// The finger at x now, the pages between lo and hi: the page to turn (-1, 1) - held there kEdgeFirstMs, then again
// every kEdgeNextMs - or 0.
int EdgeTurnAt(EdgeTurn* e, int x, int lo, int hi, unsigned long now);

// The shortcuts' tiles (4 x 2 a page, a step apart from x0, y0): the place in the list under x, y on that page, at most
// the last of count.
enum { kSlotCols = 4, kSlotRows = 2 };
int SlotAt(int x, int y, int x0, int y0, int stepX, int stepY, int page, int count);

void ItemMove(void* list, size_t size, int from, int to);   // the ones between shift by one
