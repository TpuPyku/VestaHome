// wavclip.cpp - a WAV file to play (wavclip.h)
#include <string.h>
#include "wavclip.h"

static int Get(const char* p, int k)   // little-endian, k bytes
{
    unsigned v = 0;
    for (int i = k - 1; i >= 0; i--)
        v = v << 8 | (unsigned char)p[i];
    return (int)v;
}

static bool Fmt(const char* c, int size, WavClip* w, bool* fmt)   // false: a format chunk not to play
{
    if (memcmp(c, "fmt ", 4) || size < 16)
        return true;   // (its 16 bytes there: the size checked by the caller)
    if (Get(c + 8, 2) != 1 || Get(c + 22, 2) != 16)
        return false;   // (PCM 16 bit only)
    w->ch = Get(c + 10, 2);
    w->rate = Get(c + 12, 4);
    *fmt = (w->ch == 1 || w->ch == 2) && w->rate > 0;
    return *fmt;
}

static bool Data(char* c, int size, int have, WavClip* w)   // cut short: what there is, whole frames
{
    w->data = c;
    w->bytes = (size >= 0 && size < have ? size : have) & ~(2 * w->ch - 1);
    return w->bytes > 0;
}

static bool Riff(const char* p, int n)   // a RIFF WAVE file's head
{
    return n >= 12 && !memcmp(p, "RIFF", 4) && !memcmp(p + 8, "WAVE", 4);
}

bool WavClipParse(char* p, int n, WavClip* w)
{
    if (!Riff(p, n))
        return false;
    bool fmt = false;
    for (int k = 12; k + 8 <= n;) {
        int size = Get(p + k + 4, 4);
        if (!memcmp(p + k, "data", 4))
            return fmt && Data(p + k + 8, size, n - k - 8, w);   // (its format first)
        if (size < 0 || size > n - k - 8 || !Fmt(p + k, size, w, &fmt))
            return false;
        k += 8 + size + (size & 1);
    }
    return false;
}

void WavClipScale(WavClip* w, int vol)
{
    short* s = (short*)w->data;
    for (int i = 0; i < w->bytes / 2; i++)
        s[i] = (short)(s[i] * vol / 100);
}

int WavClipMs(const WavClip* w)
{
    return (int)((double)w->bytes * 1000 / (w->rate * w->ch * 2));
}
