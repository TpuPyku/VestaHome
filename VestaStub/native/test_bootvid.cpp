// test_bootvid.cpp - the boot animation (bootvid.h) on the PC: its timing, when it goes, its colours; "test_bootvid
// <file.mpg>" decodes a whole file and writes its last frame as last.ppm.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "bootvid.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static bool Near(unsigned p, int r, int g, int b)
{
    return abs((int)(p >> 16) - r) < 3 && abs((int)(p >> 8 & 255) - g) < 3 && abs((int)(p & 255) - b) < 3;
}

static unsigned One(int y, int cb, int cr)   // a 2 x 2 picture of one colour
{
    unsigned char yy[4] = { (unsigned char)y, (unsigned char)y, (unsigned char)y, (unsigned char)y };
    unsigned char u = (unsigned char)cb, v = (unsigned char)cr;
    unsigned out[4] = { 0 };
    BootVidRgb(yy, &u, &v, 2, 1, 2, 2, out, 2);
    return out[0] == out[1] && out[0] == out[2] && out[0] == out[3] ? out[0] : 0xFFFFFFFF;
}

static int ReadFileCb(void* user, unsigned char* buf, int cap) { return (int)fread(buf, 1, cap, (FILE*)user); }

struct Mem { const char* p; int n; };
static int ReadMem(void* user, unsigned char* buf, int cap)
{
    Mem* m = (Mem*)user;
    int n = m->n < cap ? m->n : cap;
    memcpy(buf, m->p, n);
    m->p += n;
    m->n -= n;
    return n;
}

static int Play(const char* path)
{
    static unsigned px[800 * 480];
    FILE* f = fopen(path, "rb");
    BootVid* v = f ? BootVidOpen(ReadFileCb, f) : NULL;
    if (!v)
        return printf("not opened: %s\n", path), 1;
    int n = 0;
    clock_t t = clock();
    while (BootVidNext(v, px))
        n++;
    printf("%s: %.2f fps, %d frames, %.1f ms a frame\n", path, BootVidFps(v), n,
           (clock() - t) * 1000.0 / CLOCKS_PER_SEC / (n ? n : 1));
    BootVidClose(v);
    fclose(f);
    f = fopen("last.ppm", "wb");
    fprintf(f, "P6 800 480 255\n");
    for (int i = 0; i < 800 * 480; i++) {
        unsigned char c[3] = { (unsigned char)(px[i] >> 16), (unsigned char)(px[i] >> 8), (unsigned char)px[i] };
        fwrite(c, 1, 3, f);
    }
    fclose(f);
    return n ? 0 : 1;
}

int main(int argc, char** argv)
{
    if (argc > 1)
        return Play(argv[1]);
    Check(BootVidStep(0, 0, 25, 12000) == BV_SHOW, "the first frame at once");
    Check(BootVidStep(39, 1, 25, 12000) == BV_WAIT, "the second not before 40 ms");
    Check(BootVidStep(40, 1, 25, 12000) == BV_SHOW, "... and at 40 ms");
    Check(BootVidStep(120, 1, 25, 12000) == BV_SHOW, "two frames late: still shown");
    Check(BootVidStep(121, 1, 25, 12000) == BV_SKIP, "later: decoded only");
    Check(BootVidStep(5000, 4, 25, 12000) == BV_SHOW, "far behind: every 4th shown");
    Check(BootVidStep(11999, 299, 25, 12000) == BV_SHOW, "just before the cap");
    Check(BootVidStep(12000, 299, 25, 12000) == BV_END, "the cap: over");

    Check(!BootPicGone(true, true, false, false, false), "VestaHome up, the video plays: stays");
    Check(BootPicGone(false, true, false, false, false), "VestaHome up, the video over: goes");
    Check(!BootPicGone(false, false, false, false, false), "the video over, no VestaHome yet: stays");
    Check(BootPicGone(true, false, true, false, false), "the stock shell: at once");
    Check(BootPicGone(true, false, false, true, false), "a tap: at once");
    Check(BootPicGone(true, false, false, false, true), "90 s: goes");

    Check(Near(One(16, 128, 128), 0, 0, 0), "black");
    Check(Near(One(235, 128, 128), 255, 255, 255), "white");
    Check(Near(One(126, 128, 128), 128, 128, 128), "grey");
    Check(Near(One(82, 90, 240), 255, 0, 0), "red");
    Check(Near(One(145, 54, 34), 0, 255, 0), "green");
    Check(Near(One(41, 240, 110), 0, 0, 255), "blue");
    Check(One(0, 0, 0) != 0xFFFFFFFF && One(255, 255, 255) != 0xFFFFFFFF, "the ends of the range: no fall");

    Mem bad = { "not a video at all", 18 }, none = { "", 0 };
    Check(!BootVidOpen(ReadMem, &bad), "not a video: refused");
    Check(!BootVidOpen(ReadMem, &none), "an empty file: refused");
    printf("bootvid: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
