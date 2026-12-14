// srcwatch.h - a change of the MCU's source seen: ours or the user's. Ours only if we asked for that very source in
// the last kSrcOursMs (HU 2026-11-14-3: our preset after the radio key marked "ours" for 6 s whatever came - MODE to
// the SD card 3 s later was let pass, no music, no screen).
#ifndef SRCWATCH_H
#define SRCWATCH_H

enum { kSrcOursMs = 6000 };
static const unsigned kSrcAny = 0xFFFFFFFFu;   // (AUX: the MCU's number for it learnt as it comes)

static unsigned SrcBit(int src)
{
    return src >= 0 && src < 32 ? 1u << src : 0;
}

// now, asked - ticks (asked 0: never); want - the sources asked for (SrcBit); src - the one now
static bool SrcOurs(unsigned now, unsigned asked, unsigned want, int src)
{
    return asked && now - asked <= (unsigned)kSrcOursMs && (want & SrcBit(src)) != 0;
}

// MODE (not ours) from one media source to the other - the SD card 6 <-> the USB disk 7 - while our player plays:
// VestaHome's player is both, so nothing heard changes - the step passed on to the next source (the user 2026-12-14:
// from the USB music to Bluetooth only at the second press)
static bool SrcMediaHop(int from, int to, bool ours, bool playing)
{
    return !ours && playing && ((from == 6 && to == 7) || (from == 7 && to == 6));
}

// The sound pages' way to the MCU (EQ, balance: "back"s, "settings" 0x13, the page) and a source key (radio 0x7F,
// Bluetooth 0x84) share one key waiting (MainMenuKey): the sound's way starts only when none is waiting but its own
// (the user 2026-12-14: from a settings page straight to another screen - the radio's key was overwritten).
static bool SoundMenuFree(int waiting, int own)
{
    return !waiting || waiting == own;
}

#endif
