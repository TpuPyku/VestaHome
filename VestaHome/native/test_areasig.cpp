// test_areasig.cpp - a rectangle's signature (areasig.cpp) on the PC (test_areasig.bat).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "areasig.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

enum { W = 16, H = 8 };
static unsigned long s_px[W * H];

static unsigned long& At(int x, int y)   // top-down y on the bottom-up DIB
{
    return s_px[(H - 1 - y) * W + x];
}

static unsigned Sig()
{
    return AreaSig(s_px, W, H, 4, 2, 10, 6);
}

int main()
{
    for (int i = 0; i < W * H; i++)
        s_px[i] = 0x00102030 + i;
    unsigned a = Sig();
    Check(a == Sig(), "the same pixels: the same signature");
    At(5, 3) ^= 1;
    Check(Sig() != a, "a pixel inside changed: another signature");
    At(5, 3) ^= 1;
    Check(Sig() == a, "changed back: the signature back");
    At(4, 2) = 0;
    Check(Sig() != a, "the top-left corner (inside) changed: another");
    At(4, 2) = s_px[0] + 0;   // (any other value)
    unsigned c = Sig();
    At(9, 5) ^= 0x100;
    Check(Sig() != c, "the bottom-right corner (inside) changed: another");
    At(9, 5) ^= 0x100;
    At(10, 3) ^= 1;
    At(3, 3) ^= 1;
    At(5, 1) ^= 1;
    At(5, 6) ^= 1;
    Check(Sig() == c, "the pixels just outside (right, left, above, below) changed: the same");
    unsigned long two[W * H];
    memcpy(two, s_px, sizeof(two));
    At(6, 4) = 0x00AABBCC;
    At(7, 4) = 0x00112233;
    unsigned d = Sig();
    At(6, 4) = 0x00112233;
    At(7, 4) = 0x00AABBCC;
    Check(Sig() != d, "two pixels swapped: another (the order counts)");
    Check(AreaSig(s_px, W, H, 4, 2, 4, 6) == AreaSig(s_px, W, H, 0, 0, 0, 0), "an empty rectangle: the start value");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
