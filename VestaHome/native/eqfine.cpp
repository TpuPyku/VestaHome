// eqfine.cpp - the fine equalizer's own part (eqfine.h).
#include "eqfine.h"
#include <stdio.h>
#include <stdlib.h>

static Eq s_chan[EQ_CHANS];   // the music player's channel, the internet radio's

static void CALLBACK EqDsp(DWORD, DWORD, void* buf, DWORD len, void* user)   // BASS's thread: 16-bit frames
{
    Eq* e = (Eq*)user;
    EqRun(e, (short*)buf, (int)(len / 2 / e->chans));
}

typedef DWORD (WINAPI *DspFn)(DWORD, void (CALLBACK*)(DWORD, DWORD, void*, DWORD, void*), void*, int);
struct ChanInfo { DWORD freq, chans, flags, ctype, origres; void* plugin; DWORD sample; const char* filename; };
typedef BOOL (WINAPI *InfoFn)(DWORD, ChanInfo*);

static FARPROC BassFn(const char* name)
{
    HMODULE lib = GetModuleHandle(L"bass.dll");
    if (!lib)
        return NULL;
#ifdef UNDER_CE
    wchar_t w[48];
    MultiByteToWideChar(CP_ACP, 0, name, -1, w, 48);
    return GetProcAddress(lib, w);
#else
    return GetProcAddress(lib, name);
#endif
}

bool EqChanAttach(DWORD chan, int which, const int* g)
{
    static DspFn s_dsp;
    static InfoFn s_info;
    if (!s_dsp) {
        s_dsp = (DspFn)BassFn("BASS_ChannelSetDSP");
        s_info = (InfoFn)BassFn("BASS_ChannelGetInfo");
    }
    ChanInfo info;
    if (!s_dsp || !s_info || !s_info(chan, &info) || (info.flags & 0x101) || info.chans < 1 || info.chans > 2)
        return false;   // (8-bit 0x1, float 0x100: not ours)
    EqInit(&s_chan[which], g, (int)info.freq, (int)info.chans);
    s_dsp(chan, EqDsp, &s_chan[which], 0);
    return true;
}

void EqChanGains(const int* g)
{
    for (int i = 0; i < EQ_CHANS; i++)
        if (s_chan[i].rate)
            EqChange(&s_chan[i], g);
}

int EqSliderValue(int y, int top, int h)
{
    int v = (top + h / 2 - y) * 2 * EQ_MAX / h;   // tenths of a dB
    v = (v >= 0 ? v + 2 : v - 2) / 5 * 5;         // 0.5 dB steps
    return v < -EQ_MAX ? -EQ_MAX : v > EQ_MAX ? EQ_MAX : v;
}

void EqGainLabel(int g, wchar_t* v, int cap)
{
    if (g < 0 && g > -10)
        _snwprintf(v, cap, L"-0,5");
    else if (g % 10)
        _snwprintf(v, cap, L"%+d,%d", g / 10, abs(g % 10));
    else
        _snwprintf(v, cap, g ? L"%+d" : L"0", g / 10);
    v[cap - 1] = 0;
}

struct Preset { const wchar_t* name; int g[EQ_BANDS]; };
static const Preset kPresets[EQ_PRESETS] = {
    { L"Ровно", { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
    { L"Бас", { 60, 50, 35, 15, 0, 0, 0, 0, 0, 0 } },
    { L"Голос", { -30, -20, -10, 0, 15, 30, 30, 15, 0, -10 } },
    { L"Ярче", { 0, 0, 0, 0, 0, 0, 10, 25, 40, 45 } },
    { L"Тише ночью", { 30, 20, 10, 0, -10, -10, 0, 10, 20, 20 } } };

const wchar_t* EqPresetName(int p)
{
    return kPresets[p].name;
}

const int* EqPresetGains(int p)
{
    return kPresets[p].g;
}
