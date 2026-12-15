// mediastep.h: what the wheel's up / down (and the panel's phone / hang-up keys) switch.
#include "mediastep.h"
#include <stdio.h>

static int s_checks, s_failed;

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
    Check(MediaStepWhat(true, true, true, 9, true) == MS_NET, "the internet radio on: its station first");
    Check(MediaStepWhat(false, true, true, 9, true) == MS_MUSIC, "our music playing: its track");
    Check(MediaStepWhat(false, false, true, 7, true) == MS_VIDEO, "a video open: the next video");
    Check(MediaStepWhat(false, false, false, 9, true) == MS_BT, "the phone's music (source 9): the phone's track");
    Check(MediaStepWhat(false, false, false, 0, true) == MS_RADIO, "the radio (source 0): its preset");
    // VL13 2026-12-13: the list's last track ended (repeat off - stopped), the wheel's up did nothing; the media
    // source still ours - our list's track switched (round: the first after the last)
    Check(MediaStepWhat(false, false, false, 7, true) == MS_MUSIC, "media, our list stopped: its track");
    Check(MediaStepWhat(false, false, false, 7, false) == MS_NONE, "media, no list of ours: nothing");
    Check(MediaStepWhat(false, false, false, 3, true) == MS_NONE, "another source (AUX): nothing");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
