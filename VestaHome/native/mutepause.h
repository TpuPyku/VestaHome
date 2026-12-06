// mutepause.h - MUTE as a pause (the user 2026-12-06: the wheel's MUTE pauses the music and the video from the card
// and the phone's music; on the radio and the internet radio it is the sound off). The MCU mutes by itself (only
// 0x3109 tells, the panel's and the wheel's alike): muted - what plays is paused; the mute taken off - what MUTE paused
// plays again, so the sound and the pause go together. Plain functions, tested by test_mutepause.
#ifndef MUTEPAUSE_H
#define MUTEPAUSE_H

enum { MPK_NONE, MPK_MUSIC, MPK_VIDEO, MPK_BT };   // what plays (MPK_NONE: nothing, or the radio's)
enum { MPA_NONE, MPA_PAUSE, MPA_RESUME };

// The mute now on / off; playing - what plays now; paused - what MUTE paused (MPK_NONE: nothing).
static int MutePauseStep(bool muted, int playing, int paused)
{
    if (muted)
        return playing != MPK_NONE ? MPA_PAUSE : MPA_NONE;
    return paused != MPK_NONE && playing == MPK_NONE ? MPA_RESUME : MPA_NONE;
}

#endif
