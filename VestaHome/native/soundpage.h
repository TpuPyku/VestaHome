// soundpage.h - what waits for the MCU's sound pages (vh_sound.inc): the MCU takes the equalizer and the loudness only
// on its page 0xE6, the balance only on 0xE4. The loudness (back 2026-12-24: the user measured a difference) was
// removed on 2026-11-12 as doing nothing - its keys went with no page opened, and the MCU did not answer them.
#ifndef SOUNDPAGE_H
#define SOUNDPAGE_H

enum { SND_PAGE_EQ = 0xE6, SND_PAGE_BAL = 0xE4 };
enum { SND_BANDS = 7, SND_LOUD = 8, SND_BAL = 16 };   // waiting: the three bands' bits, the loudness, the balance

static int SndPageBits(int page)   // what that page takes
{
    return page == SND_PAGE_EQ ? SND_BANDS | SND_LOUD : SND_BAL;
}

static int SndPageNext(int waiting)   // the page to open for what waits; 0 - nothing does
{
    return waiting & SndPageBits(SND_PAGE_EQ) ? SND_PAGE_EQ : waiting & SND_BAL ? SND_PAGE_BAL : 0;
}

static int LoudKey(bool on)   // the shell's keys (CAudioEffectDlg's ON / OFF)
{
    return on ? 0x93 : 0x94;
}

// The MCU's report (0x310A 00 <v>, at its page's opening; -1: none yet) into our switch, unless ours waits to be sent
// (the page reports the old state first). True: the switch changed.
static bool LoudTake(int mcu, int waiting, bool* ours)
{
    if (mcu < 0 || (waiting & SND_LOUD) || *ours == (mcu != 0))
        return false;
    *ours = mcu != 0;
    return true;
}

#endif
