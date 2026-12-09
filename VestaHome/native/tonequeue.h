// tonequeue.h - the tones of a call (DTMF) sent to the phone one at a time (the user 2026-12-09: the keypad in a
// call, for the tone menus; the saved sequences). The proxy takes one command at a time and the phone needs a gap
// between tones, so VestaHome holds them here and gives the next when it is due. ',' - a pause. Pure, header only
// (test_tonequeue).
#pragma once
#include <windows.h>

enum { kToneGapMs = 250, kTonePauseMs = 2000, kToneCap = 64 };

struct ToneQueue {
    wchar_t q[kToneCap];
    int     n;
    DWORD   due;    // the next not before this tick
    bool    sent;   // due set by a tone or a pause (cleared: none)
};

static void ToneClear(ToneQueue* t)
{
    t->n = 0;
    t->sent = false;   // (due: set by the next add)
}

static int ToneLeft(const ToneQueue* t)
{
    return t->n;
}

static bool ToneKey(wchar_t c)   // what a phone takes as a tone (and the pause)
{
    return (c >= L'0' && c <= L'9') || c == L'*' || c == L'#' || (c >= L'A' && c <= L'D') || c == L',';
}

// The tone keys of s added (others dropped); false: no room for all (what fits added). An idle queue starts now.
static bool ToneAdd(ToneQueue* t, const wchar_t* s, DWORD now)
{
    LONG wait = (LONG)(t->due - now);
    if (!t->n && (!t->sent || wait < 0 || wait > kTonePauseMs))   // (long idle, the tick gone round too: no wait)
        t->due = now;
    for (; *s; s++) {
        if (!ToneKey(*s))
            continue;
        if (t->n == kToneCap)
            return false;
        t->q[t->n++] = *s;
    }
    return true;
}

// The tone to send now, 0: none due; a pause waits on its own.
static wchar_t ToneTake(ToneQueue* t, DWORD now)
{
    while (t->n && (LONG)(now - t->due) >= 0) {
        wchar_t c = t->q[0];
        memmove(t->q, t->q + 1, (t->n - 1) * sizeof(wchar_t));
        t->n--;
        t->sent = true;
        if (c == L',') {
            t->due = now + kTonePauseMs;
            continue;
        }
        t->due = now + kToneGapMs;
        return c;
    }
    return 0;
}

// The saved sequences (the keypad in a call: tapped - sent): kToneSlots of them, one text "a|b|c" in the ini (sealed
// there with the unit's key - a bank's PIN may be among them). Only tone keys kept, each cut to kToneSlotLen - 1.
enum { kToneSlots = 3, kToneSlotLen = 33 };

static void ToneSlotsSplit(const wchar_t* s, wchar_t out[kToneSlots][kToneSlotLen])
{
    int k = 0, n = 0;
    for (int i = 0; i < kToneSlots; i++)
        out[i][0] = 0;
    for (; *s && k < kToneSlots; s++) {
        if (*s == L'|') {
            k++;
            n = 0;
        } else if (ToneKey(*s) && n < kToneSlotLen - 1) {
            out[k][n++] = *s;
            out[k][n] = 0;
        }
    }
}

static void ToneSlotsJoin(wchar_t in[kToneSlots][kToneSlotLen], wchar_t* out, int cap)
{
    int n = 0;
    for (int i = 0; i < kToneSlots; i++) {
        if (i && n < cap - 1)
            out[n++] = L'|';
        for (const wchar_t* p = in[i]; *p && n < cap - 1; p++)
            out[n++] = *p;
    }
    out[n] = 0;
}
