// test_carry.cpp - carry.cpp on the PC (test_carry.bat).
#include <stdio.h>
#include "carry.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void TestEdge()
{
    EdgeTurn e;
    EdgeTurnStart(&e, 400, 0, 800);
    Check(EdgeTurnAt(&e, 400, 0, 800, 1000) == 0, "in the middle: nothing");
    Check(EdgeTurnAt(&e, 761, 0, 800, 1100) == 0 && e.dir == 1, "at the right edge: not at once");
    Check(EdgeTurnAt(&e, 770, 0, 800, 1549) == 0, "a moment short");
    Check(EdgeTurnAt(&e, 770, 0, 800, 1550) == 1, "held: the next page");
    Check(EdgeTurnAt(&e, 770, 0, 800, 2449) == 0, "the one after: later");
    Check(EdgeTurnAt(&e, 770, 0, 800, 2450) == 1, "still held: one more");
    Check(EdgeTurnAt(&e, 39, 0, 800, 2460) == 0 && e.dir == -1, "the other edge: its own wait");
    Check(EdgeTurnAt(&e, 39, 0, 800, 2910) == -1, "the page before");
    Check(EdgeTurnAt(&e, 40, 0, 800, 5000) == 0 && e.dir == 0, "off the edge");
    Check(EdgeTurnAt(&e, 760, 0, 800, 9000) == 0 && e.dir == 0, "just short of the right one");
    Check(EdgeTurnAt(&e, 10, 0, 800, 9100) == 0 && EdgeTurnAt(&e, 10, 0, 800, 9549) == 0, "back: waited for anew");
}

static void TestEdgeTaken()
{
    EdgeTurn e;
    EdgeTurnStart(&e, 20, 0, 800);
    Check(EdgeTurnAt(&e, 20, 0, 800, 0) == 0 && e.dir == 0 && EdgeTurnAt(&e, 20, 0, 800, 5000) == 0,
          "taken at the edge: no turn");
    EdgeTurnAt(&e, 60, 0, 800, 5100);
    EdgeTurnAt(&e, 20, 0, 800, 5200);
    Check(EdgeTurnAt(&e, 20, 0, 800, 5650) == -1, "gone and back: turns");
    EdgeTurnStart(&e, 400, 0, 800);
    EdgeTurnAt(&e, 780, 0, 800, 0);
    Check(EdgeTurnAt(&e, 780, 0, 800, 450) == 1, "taken in the middle, first seen at the edge (a slow unit): turns");
    EdgeTurnStart(&e, 300, 94, 800);
    EdgeTurnAt(&e, 300, 94, 800, 0);
    EdgeTurnAt(&e, 133, 94, 800, 10);
    Check(e.dir == -1, "the left edge right of the bar");
    EdgeTurnAt(&e, 134, 94, 800, 20);
    Check(e.dir == 0, "past its zone");
    EdgeTurnStart(&e, 300, 0, 800);
    EdgeTurnAt(&e, 300, 0, 800, 0xFFFFFF00UL);
    EdgeTurnAt(&e, 790, 0, 800, 0xFFFFFF00UL);
    Check(EdgeTurnAt(&e, 790, 0, 800, 0xFFFFFFF0UL) == 0 && EdgeTurnAt(&e, 790, 0, 800, 0xC2UL) == 1,
          "the clock's wrap");
}

static int Slot(int x, int y, int page, int count) { return SlotAt(x, y, 16, 112, 194, 138, page, count); }

static void TestSlot()
{
    Check(Slot(16, 112, 0, 20) == 0 && Slot(209, 249, 0, 20) == 0, "the first tile, its corners");
    Check(Slot(210, 112, 0, 20) == 1 && Slot(16, 250, 0, 20) == 4, "the next column, the next row");
    Check(Slot(799, 479, 0, 20) == 7, "past the last: the last of the page");
    Check(Slot(-5, 0, 1, 20) == 8, "before the first: the first of its page");
    Check(Slot(799, 112, 2, 20) == 19, "at most the list's last");
    Check(Slot(400, 300, 0, 1) == 0, "a list of one");
}

static void TestMove()
{
    int a[5] = { 0, 1, 2, 3, 4 };
    ItemMove(a, sizeof(int), 1, 3);
    Check(a[0] == 0 && a[1] == 2 && a[2] == 3 && a[3] == 1 && a[4] == 4, "forward");
    ItemMove(a, sizeof(int), 3, 1);
    Check(a[1] == 1 && a[2] == 2 && a[3] == 3, "back again");
    ItemMove(a, sizeof(int), 4, 0);
    Check(a[0] == 4 && a[1] == 0 && a[4] == 3, "the last to the front");
    ItemMove(a, sizeof(int), 2, 2);
    Check(a[2] == 1, "to its own place");
}

int main()
{
    TestEdge();
    TestEdgeTaken();
    TestSlot();
    TestMove();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
