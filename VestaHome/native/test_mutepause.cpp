// test_mutepause.cpp - mutepause.h: MUTE (the panel's or the wheel's) as a pause of the music, the video and the
// phone's music (test_mutepause.bat).
#include <stdio.h>
#include "mutepause.h"

static int s_failed, s_checks;
static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

int main()
{
    Check(MutePauseStep(true, MPK_MUSIC, MPK_NONE) == MPA_PAUSE, "on: the music playing - paused");
    Check(MutePauseStep(true, MPK_VIDEO, MPK_NONE) == MPA_PAUSE, "on: the video playing - paused");
    Check(MutePauseStep(true, MPK_BT, MPK_NONE) == MPA_PAUSE, "on: the phone's music playing - paused");
    Check(MutePauseStep(true, MPK_NONE, MPK_NONE) == MPA_NONE, "on: the radio / the internet radio - the sound off only");
    Check(MutePauseStep(false, MPK_NONE, MPK_MUSIC) == MPA_RESUME, "off: paused by MUTE - on again");
    Check(MutePauseStep(false, MPK_NONE, MPK_BT) == MPA_RESUME, "off: the phone's paused by MUTE - on again");
    Check(MutePauseStep(false, MPK_NONE, MPK_NONE) == MPA_NONE, "off: not paused by MUTE - nothing");
    Check(MutePauseStep(false, MPK_MUSIC, MPK_MUSIC) == MPA_NONE, "off: played again meanwhile - nothing");
    Check(MutePauseStep(false, MPK_VIDEO, MPK_MUSIC) == MPA_NONE, "off: another one plays now - nothing");
    Check(MutePauseStep(true, MPK_MUSIC, MPK_MUSIC) == MPA_PAUSE, "on again: playing again - paused again");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
