// pngwrite.cpp - a minimal PNG writer (pngwrite.h).
#include "pngwrite.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned long Crc32(unsigned long c, const unsigned char* p, unsigned long n)
{
    c = ~c;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++)
            c = (c >> 1) ^ (0xEDB88320UL & (0 - (c & 1)));
    }
    return ~c;
}

static void PutBE(unsigned char* p, unsigned long v)
{
    p[0] = (unsigned char)(v >> 24);
    p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);
    p[3] = (unsigned char)v;
}

static void PngChunk(FILE* f, const char* type, const unsigned char* data, unsigned long n)
{
    unsigned char b[4];
    PutBE(b, n);
    fwrite(b, 1, 4, f);
    fwrite(type, 1, 4, f);
    fwrite(data, 1, n, f);
    PutBE(b, Crc32(Crc32(0, (const unsigned char*)type, 4), data, n));
    fwrite(b, 1, 4, f);
}

// The zlib stream of raw bytes in "stored" blocks (at most 65535 each) and its Adler-32; its end
static unsigned char* Stored(unsigned char* q, const unsigned char* raw, unsigned long n)
{
    *q++ = 0x78;
    *q++ = 0x01;
    for (unsigned long i = 0; i < n; i += 65535) {
        unsigned long k = n - i < 65535 ? n - i : 65535;
        *q++ = i + k == n ? 1 : 0;
        *q++ = (unsigned char)k;
        *q++ = (unsigned char)(k >> 8);
        *q++ = (unsigned char)~k;
        *q++ = (unsigned char)(~k >> 8);
        memcpy(q, raw + i, k);
        q += k;
    }
    unsigned long a = 1, b = 0;
    for (unsigned long i = 0; i < n; i++) {
        a = (a + raw[i]) % 65521;
        b = (b + a) % 65521;
    }
    PutBE(q, (b << 16) | a);
    return q + 4;
}

static bool PngFile(const wchar_t* path, const unsigned char* hdr, const unsigned char* z, unsigned long n)
{
    FILE* f = _wfopen(path, L"wb");
    if (!f)
        return false;
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    PngChunk(f, "IHDR", hdr, 13);
    PngChunk(f, "IDAT", z, n);
    PngChunk(f, "IEND", NULL, 0);
    fclose(f);
    return true;
}

bool WritePng(const wchar_t* path, const unsigned char* px, int w, int h, int ch)
{
    unsigned long line = w * ch + 1, raw = line * h;
    unsigned char* rows = (unsigned char*)malloc(raw);
    unsigned char* z = (unsigned char*)malloc(raw + raw / 65535 * 5 + 16);
    bool ok = rows && z;
    if (ok) {
        for (int y = 0; y < h; y++) {
            rows[y * line] = 0;   // filter: none
            memcpy(rows + y * line + 1, px + y * w * ch, w * ch);
        }
        unsigned char* q = Stored(z, rows, raw);
        unsigned char hdr[13];
        PutBE(hdr, w);
        PutBE(hdr + 4, h);
        hdr[8] = 8;
        hdr[9] = ch == 4 ? 6 : 2;
        hdr[10] = hdr[11] = hdr[12] = 0;
        ok = PngFile(path, hdr, z, (unsigned long)(q - z));
    }
    free(rows);
    free(z);
    return ok;
}
