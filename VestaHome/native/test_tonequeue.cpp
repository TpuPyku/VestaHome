// test_tonequeue.cpp - the call's tones sent one at a time (tonequeue.h), on the PC.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "tonequeue.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

// What the queue gives from t0 every 10 ms for ms: the tones in order, '.' between them for nothing
static const char* Run(ToneQueue* q, DWORD t0, int ms)
{
    static char out[512];
    int n = 0;
    for (int t = 0; t <= ms && n < 500; t += 10) {
        wchar_t c = ToneTake(q, t0 + t);
        if (c)
            out[n++] = (char)c;
    }
    out[n] = 0;
    return out;
}

static DWORD When(ToneQueue* q, DWORD t0, int ms, wchar_t want)   // the ms from t0 the tone want came, -1: never
{
    for (int t = 0; t <= ms; t += 10)
        if (ToneTake(q, t0 + t) == want)
            return t;
    return (DWORD)-1;
}

int main()
{
    ToneQueue q;
    ToneClear(&q);
    Check(ToneTake(&q, 1000) == 0 && ToneLeft(&q) == 0, "empty: nothing");

    Check(ToneAdd(&q, L"12#", 1000) && ToneLeft(&q) == 3, "added: three");
    Check(ToneTake(&q, 1000) == L'1', "the first at once");
    Check(ToneTake(&q, 1000 + kToneGapMs - 1) == 0, "the next not before the gap");
    Check(ToneTake(&q, 1000 + kToneGapMs) == L'2', "the next after the gap");
    Check(!strcmp(Run(&q, 1000 + kToneGapMs, 1000), "#") && ToneLeft(&q) == 0, "the last, then nothing");

    ToneClear(&q);
    ToneAdd(&q, L"1,2", 5000);
    Check(ToneTake(&q, 5000) == L'1', "pause: the tone before it");
    Check(When(&q, 5000, 5000, L'2') == (DWORD)(kToneGapMs + kTonePauseMs), "pause: the gap, then the pause");

    ToneClear(&q);
    ToneAdd(&q, L",9", 7000);
    Check(When(&q, 7000, 5000, L'9') == (DWORD)kTonePauseMs, "a pause first: the tone after it");

    ToneClear(&q);
    ToneAdd(&q, L"1a2 *-0ABCD#", 100);
    Check(!strcmp(Run(&q, 100, 5000), "12*0ABCD#"), "the tone keys kept (0-9 * # A-D), others dropped");

    ToneClear(&q);   // a tone typed just after one sent: the gap kept
    ToneAdd(&q, L"5", 2000);
    ToneTake(&q, 2000);
    ToneAdd(&q, L"6", 2050);
    Check(ToneTake(&q, 2050) == 0 && ToneTake(&q, 2000 + kToneGapMs) == L'6', "typed in the gap: after it");

    ToneClear(&q);   // long idle (even GetTickCount gone round): at once
    ToneAdd(&q, L"7", 0x10);
    ToneTake(&q, 0x10);
    ToneAdd(&q, L"8", 0x10 + 0x90000000u);
    Check(ToneTake(&q, 0x10 + 0x90000000u) == L'8', "after a long idle: at once");
    ToneClear(&q);
    ToneAdd(&q, L"3", 0xFFFFFF00u);
    ToneTake(&q, 0xFFFFFF00u);
    ToneAdd(&q, L"4", 0xFFFFFF10u);
    Check(ToneTake(&q, 0xFFFFFF00u + kToneGapMs) == L'4', "the gap over the tick's wrap");

    ToneClear(&q);   // typed just as a pause began: the pause kept
    ToneAdd(&q, L"1,", 3000);
    ToneTake(&q, 3000);
    ToneTake(&q, 3000 + kToneGapMs);   // (the pause taken: 2 s from here)
    ToneAdd(&q, L"2", 3000 + kToneGapMs);
    Check(ToneTake(&q, 3000 + kToneGapMs) == 0 && ToneTake(&q, 3000 + kToneGapMs + kTonePauseMs) == L'2',
          "typed as a pause began: after it");

    ToneClear(&q);   // full: what fits
    wchar_t many[kToneCap + 11];
    for (int i = 0; i < kToneCap + 10; i++)
        many[i] = L'5';
    many[kToneCap + 10] = 0;
    Check(!ToneAdd(&q, many, 0) && ToneLeft(&q) == kToneCap, "full: refused past the room, what fits kept");
    Check(ToneAdd(&q, L"", 0) && ToneLeft(&q) == kToneCap, "nothing to add: fine");
    ToneTake(&q, 0);
    Check(ToneAdd(&q, L"9", 0) && ToneLeft(&q) == kToneCap, "a place freed: taken");
    Check(!ToneAdd(&q, L"x9", 0) && ToneLeft(&q) == kToneCap, "full again: refused");
    ToneClear(&q);
    Check(ToneLeft(&q) == 0 && ToneTake(&q, 0) == 0, "cleared: nothing");

    // the saved sequences: one text "a|b|c" in the ini (sealed there)
    wchar_t sl[kToneSlots][kToneSlotLen], text[kToneSlots * kToneSlotLen + 8];
    ToneSlotsSplit(L"123#|,,4*|", sl);
    Check(!wcscmp(sl[0], L"123#") && !wcscmp(sl[1], L",,4*") && !sl[2][0], "slots: split");
    ToneSlotsJoin(sl, text, sizeof(text) / sizeof(text[0]));
    Check(!wcscmp(text, L"123#|,,4*|"), "slots: joined back");
    ToneSlotsSplit(L"9", sl);
    Check(!wcscmp(sl[0], L"9") && !sl[1][0] && !sl[2][0], "slots: fewer parts - the rest empty");
    ToneSlotsSplit(L"", sl);
    Check(!sl[0][0] && !sl[1][0] && !sl[2][0], "slots: none");
    ToneSlotsSplit(L"1x2|3 4|5|6", sl);
    Check(!wcscmp(sl[0], L"12") && !wcscmp(sl[1], L"34") && !wcscmp(sl[2], L"5"), "slots: no tone keys, no 4th");
    wchar_t lng[80];
    for (int i = 0; i < 79; i++)
        lng[i] = L'7';
    lng[79] = 0;
    ToneSlotsSplit(lng, sl);
    Check(wcslen(sl[0]) == kToneSlotLen - 1 && !sl[1][0], "slots: a long one cut, not spilt into the next");
    struct { wchar_t s[kToneSlots][kToneSlotLen]; wchar_t guard; } g;   // nothing written past the slots
    g.guard = L'Z';
    ToneSlotsSplit(L"1|2|3|4|5", g.s);
    Check(g.guard == L'Z' && !wcscmp(g.s[2], L"3"), "slots: nothing past the last");
    wchar_t four[4];
    ToneSlotsSplit(L"12|34", sl);
    ToneSlotsJoin(sl, four, 4);
    Check(!wcscmp(four, L"12|"), "slots: the bar in the last room");
    wchar_t tiny[6];
    ToneSlotsSplit(L"12|34|56", sl);
    ToneSlotsJoin(sl, tiny, 6);
    Check(!wcscmp(tiny, L"12|34"), "slots: joined into little room - cut, ended");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
