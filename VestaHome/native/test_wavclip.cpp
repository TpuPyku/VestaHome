// test_wavclip.cpp - a WAV file to play (wavclip.cpp), on the PC (test_wavclip.bat).
#include <stdio.h>
#include <string.h>
#include "wavclip.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void Put32(char* p, int v)
{
    for (int i = 0; i < 4; i++)
        p[i] = (char)(v >> 8 * i);
}

static void Put16(char* p, int v)
{
    p[0] = (char)v;
    p[1] = (char)(v >> 8);
}

// A file: RIFF, an extra chunk (odd: padded) when list, fmt, data of n bytes; its length
static int Make(char* f, int ch, int rate, int bits, int tag, int n, bool list)
{
    memcpy(f, "RIFF\0\0\0\0WAVE", 12);
    int k = 12;
    if (list) {
        memcpy(f + k, "LIST", 4);
        Put32(f + k + 4, 3);
        k += 8 + 4;
    }
    memcpy(f + k, "fmt ", 4);
    Put32(f + k + 4, 16);
    Put16(f + k + 8, tag);
    Put16(f + k + 10, ch);
    Put32(f + k + 12, rate);
    Put32(f + k + 16, rate * ch * bits / 8);
    Put16(f + k + 20, ch * bits / 8);
    Put16(f + k + 22, bits);
    k += 24;
    memcpy(f + k, "data", 4);
    Put32(f + k + 4, n);
    k += 8;
    for (int i = 0; i < n; i += 2)
        Put16(f + k + i, 1000);
    Put32(f + 4, k + n - 8);
    return k + n;
}

static void TestParse()
{
    static char f[2048];
    WavClip w;
    int n = Make(f, 1, 44100, 16, 1, 882, false);
    Check(WavClipParse(f, n, &w) && w.rate == 44100 && w.ch == 1 && w.bytes == 882 && w.data == f + 44,
          "parse: mono 44.1 kHz");
    Check(WavClipMs(&w) == 10, "parse: 882 bytes mono 44.1 kHz - 10 ms");
    n = Make(f, 2, 48000, 16, 1, 1920, true);
    Check(WavClipParse(f, n, &w) && w.ch == 2 && w.rate == 48000 && w.data == f + 12 + 12 + 24 + 8,
          "parse: stereo, a LIST before (odd: padded)");
    Check(WavClipMs(&w) == 10, "parse: stereo 48 kHz - 10 ms");
    Check(WavClipParse(f, n - 100, &w) && w.bytes == 1920 - 100, "parse: data cut short - what there is");
    n = Make(f, 1, 22050, 8, 1, 100, false);
    Check(!WavClipParse(f, n, &w), "parse: 8 bit - not");
    n = Make(f, 1, 22050, 16, 3, 100, false);
    Check(!WavClipParse(f, n, &w), "parse: not PCM - not");
    n = Make(f, 3, 22050, 16, 1, 100, false);
    Check(!WavClipParse(f, n, &w), "parse: 3 channels - not");
    n = Make(f, 1, 0, 16, 1, 100, false);
    Check(!WavClipParse(f, n, &w), "parse: no rate - not");
    n = Make(f, 1, 22050, 16, 1, 100, false);
    memcpy(f + 8, "AVI ", 4);
    Check(!WavClipParse(f, n, &w), "parse: not WAVE - not");
    n = Make(f, 1, 22050, 16, 1, 100, false);
    Check(!WavClipParse(f, 40, &w) && !WavClipParse(f, 11, &w), "parse: no data chunk, too short - not");
    memcpy(f + 36, "junk", 4);
    Check(!WavClipParse(f, n, &w), "parse: no data at all - not");
    n = Make(f, 1, 22050, 16, 1, 0, false);
    Check(!WavClipParse(f, n, &w), "parse: data empty - not");
    n = Make(f, 1, 22050, 16, 1, 100, false);
    Put32(f + 16, 0x7FFFFFF0);
    Check(!WavClipParse(f, n, &w), "parse: a chunk's size past the end - not");
}

static void Put4(char* p, const char* id, int v)
{
    memcpy(p, id, 4);
    Put32(p + 4, v);
}

static void TestChunks()   // the chunks' order and sizes
{
    static char f[2048];
    WavClip w;
    int n = Make(f, 1, 8000, 16, 1, 100, false);
    memcpy(f, "RIFX", 4);
    Check(!WavClipParse(f, n, &w), "chunks: not RIFF - not");
    n = Make(f, 1, 8000, 16, 1, 100, false);
    Put4(f + n, "LIST", 6);   // (a chunk after the data: the data's own size counts)
    Check(WavClipParse(f, n + 14, &w) && w.bytes == 100, "chunks: the data's size, not the file's rest");
    n = Make(f, 1, 8000, 16, 1, 101, false);
    Check(WavClipParse(f, n, &w) && w.bytes == 100, "chunks: mono - whole samples");
    n = Make(f, 2, 8000, 16, 1, 102, false);
    Check(WavClipParse(f, n, &w) && w.bytes == 100, "chunks: stereo - whole frames");
    n = Make(f, 1, 8000, 16, 1, 100, false);
    Put32(f + 40, -2);
    Check(WavClipParse(f, n, &w) && w.bytes == 100, "chunks: the data's size broken - what there is");
    char g[128];
    memcpy(g, "RIFF\0\0\0\0WAVE", 12);
    Put4(g + 12, "data", 8);
    memset(g + 20, 0, 8);
    Check(!WavClipParse(g, 28, &w), "chunks: the data before its format - not");
    n = Make(f, 1, 8000, 16, 1, 100, false);
    memmove(f + 20, f + 12, n - 12);
    Put4(f + 12, "fact", 0);   // (an empty chunk before the format)
    Check(WavClipParse(f, n + 8, &w) && w.bytes == 100 && w.rate == 8000, "chunks: an empty one skipped");
    n = Make(f, 1, 8000, 16, 1, 100, false);
    memmove(f + 40, f + 12, n - 12);
    Put4(f + 12, "LIST", 20);   // (a big chunk before the format: not taken for it)
    memset(f + 20, 'x', 20);
    Check(WavClipParse(f, n + 28, &w) && w.bytes == 100, "chunks: a long one before the format skipped");
    n = Make(f, 1, 8000, 16, 1, 0, false);
    Put4(f + n, "LIST", 6);
    Check(!WavClipParse(f, n + 14, &w), "chunks: the data empty, more after it - not");
}

static void TestScale()
{
    static char f[256];
    WavClip w;
    int n = Make(f, 1, 8000, 16, 1, 8, false);
    WavClipParse(f, n, &w);
    Put16(w.data + 2, -1000);
    WavClipScale(&w, 50);
    short* s = (short*)w.data;
    Check(s[0] == 500 && s[1] == -500 && s[3] == 500, "scale: half");
    WavClipScale(&w, 100);
    Check(s[0] == 500, "scale: 100 - as it is");
    WavClipScale(&w, 0);
    Check(s[0] == 0 && s[1] == 0, "scale: 0 - silent");
}

int main()
{
    TestParse();
    TestChunks();
    TestScale();
    printf("test_wavclip: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
