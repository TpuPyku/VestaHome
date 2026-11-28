// test_zonepart.cpp - a partial frame's buttons against the full frame's (zonepart.cpp) on the PC (test_zonepart.bat).
#include <windows.h>
#include <stdio.h>
#include "zonepart.h"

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
    RECT rc[2] = { { 24, 124, 50, 150 }, { 82, 124, 108, 150 } };   // the radio widget's arrows (WRadio)
    Check(ZoneSame(&rc[1], 82, 124, 26, 26), "the same place: kept (its preset taken from the frame now)");
    Check(ZoneSame(&rc[0], 24, 124, 26, 26), "the first one, the same place: kept");
    Check(!ZoneSame(&rc[1], 83, 124, 26, 26), "moved right: the layout changed - the whole frame");
    Check(!ZoneSame(&rc[1], 82, 125, 26, 26), "moved down: the whole frame");
    Check(!ZoneSame(&rc[1], 82, 124, 27, 26), "wider: the whole frame");
    Check(!ZoneSame(&rc[1], 82, 124, 26, 27), "taller: the whole frame");
    Check(!ZoneSame(NULL, 24, 124, 26, 26), "more buttons than the full frame had (none there): the whole frame");
    RECT view = { 240, 64, 784, 400 };   // a settings page that scrolls
    RECT r = { 256, 371, 676, 428 };     // its last row, half under the view (2026-11-29)
    ZoneClip(&r, &view);
    Check(r.top == 371 && r.bottom == 400 && r.left == 256 && r.right == 676, "a row half under the view: cut at its bottom");
    RECT u = { 256, 40, 676, 97 };
    ZoneClip(&u, &view);
    Check(u.top == 64 && u.bottom == 97, "a row half above the view: cut at its top");
    RECT o = { 256, 420, 676, 477 };
    ZoneClip(&o, &view);
    Check(o.top == 420 && o.bottom == 420, "a row wholly under the view: no height (no tap)");
    RECT in = { 256, 100, 676, 157 };
    ZoneClip(&in, &view);
    Check(in.top == 100 && in.bottom == 157, "a row inside: as it is");
    RECT edge = { 256, 64, 676, 400 };
    ZoneClip(&edge, &view);
    Check(edge.top == 64 && edge.bottom == 400, "exactly the view: as it is");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
