// test_pngwrite.cpp - pngwrite.cpp on the PC (test_pngwrite.bat): PNGs written and read back by stb_image (RGBA, RGB,
// more than one stored block), their bytes' frame (signature, IHDR, the CRCs stb_image does not check). obj\png_t\.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pngwrite.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static wchar_t s_dir[MAX_PATH];

static unsigned char* ReadBytes(const wchar_t* path, int* n)
{
    FILE* f = _wfopen(path, L"rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    *n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char* b = (unsigned char*)malloc(*n);
    *n = (int)fread(b, 1, *n, f);
    fclose(f);
    return b;
}

static unsigned long Crc(const unsigned char* p, int n)   // (bit by bit: not the writer's)
{
    unsigned long c = 0xFFFFFFFFUL;
    for (int i = 0; i < n; i++)
        for (int k = 0; k < 8; k++)
            c = ((c ^ (p[i] >> k)) & 1) ? (c >> 1) ^ 0xEDB88320UL : c >> 1;
    return c ^ 0xFFFFFFFFUL;
}

static unsigned long BE(const unsigned char* p)
{
    return (unsigned long)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

// The chunks' CRCs right, IHDR's size and colour type; the chunk types in order
static bool Frame(const unsigned char* b, int n, int w, int h, int type)
{
    if (n < 8 || memcmp(b, "\x89PNG\r\n\x1a\n", 8))
        return false;
    const char* want[3] = { "IHDR", "IDAT", "IEND" };
    int at = 8;
    for (int i = 0; i < 3; i++) {
        unsigned long len = BE(b + at);
        if (at + 12 + (int)len > n || memcmp(b + at + 4, want[i], 4) || Crc(b + at + 4, len + 4) != BE(b + at + 8 + len))
            return false;
        if (i == 0 && (BE(b + at + 8) != (unsigned long)w || BE(b + at + 12) != (unsigned long)h || b[at + 16] != 8
                       || b[at + 17] != type))
            return false;
        at += 12 + len;
    }
    return at == n;
}

// IDAT's Adler-32 (its last 4 bytes) of the rows with their filter bytes (stb_image does not check it)
static bool Adler(const unsigned char* b, const unsigned char* px, int w, int h, int ch)
{
    unsigned long a = 1, s = 0;
    for (int y = 0; y < h; y++)
        for (int x = -1; x < w * ch; x++) {
            a = (a + (x < 0 ? 0 : px[y * w * ch + x])) % 65521;
            s = (s + a) % 65521;
        }
    unsigned long len = BE(b + 33);
    return BE(b + 41 + len - 4) == (s << 16 | a);
}

static void Round(const char* name, int w, int h, int ch)
{
    unsigned char* px = (unsigned char*)malloc(w * h * ch);
    for (int i = 0; i < w * h * ch; i++)
        px[i] = (unsigned char)(i * 7 + i / 3);
    wchar_t path[MAX_PATH];
    _snwprintf(path, MAX_PATH, L"%s\\%S.png", s_dir, name);
    char what[96];
    _snprintf(what, 96, "%s: written", name);
    Check(WritePng(path, px, w, h, ch), what);
    int n = 0;
    unsigned char* b = ReadBytes(path, &n);
    _snprintf(what, 96, "%s: its chunks and CRCs, IHDR", name);
    Check(b && Frame(b, n, w, h, ch == 4 ? 6 : 2) && Adler(b, px, w, h, ch), what);
    int rw, rh, rc;
    unsigned char* back = b ? stbi_load_from_memory(b, n, &rw, &rh, &rc, ch) : NULL;
    _snprintf(what, 96, "%s: read back the same", name);
    Check(back && rw == w && rh == h && rc == ch && !memcmp(back, px, w * h * ch), what);
    stbi_image_free(back);
    free(b);
    free(px);
}

int main()
{
    GetCurrentDirectory(MAX_PATH, s_dir);
    wcscat(s_dir, L"\\obj\\png_t");
    CreateDirectory(s_dir, NULL);
    Round("rgba", 64, 64, 4);
    Round("rgb", 5, 3, 3);
    Round("one", 1, 1, 4);
    Round("blocks", 200, 100, 4);   // 80100 bytes: two stored blocks
    Round("exact", 65535 / 4 - 1, 1, 4);   // 65532 + the filter byte: 65533, one block
    wchar_t bad[MAX_PATH];
    _snwprintf(bad, MAX_PATH, L"%s\\no folder\\x.png", s_dir);
    unsigned char px[4] = { 1, 2, 3, 4 };
    Check(!WritePng(bad, px, 1, 1, 4), "a folder not there: false");
    printf("test_pngwrite: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
