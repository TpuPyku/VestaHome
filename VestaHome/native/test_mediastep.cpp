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
    Check(MediaStepWhat(true, true, true, false, 9, true) == MS_NET, "the internet radio on: its station first");
    Check(MediaStepWhat(false, true, true, false, 9, true) == MS_MUSIC, "our music playing: its track");
    Check(MediaStepWhat(false, false, true, false, 7, true) == MS_VIDEO, "a video open: the next video");
    Check(MediaStepWhat(false, false, false, false, 9, true) == MS_BT, "the phone's music (source 9): the phone's track");
    Check(MediaStepWhat(false, false, false, false, 0, true) == MS_RADIO, "the radio (source 0): its preset");
    // VL13 2026-12-13: the list's last track ended (repeat off - stopped), the wheel's up did nothing; the media
    // source still ours - our list's track switched (round: the first after the last)
    Check(MediaStepWhat(false, false, false, false, 7, true) == MS_MUSIC, "media, our list stopped: its track");
    Check(MediaStepWhat(false, false, false, false, 7, false) == MS_NONE, "media, no list of ours: nothing");
    Check(MediaStepWhat(false, false, false, false, 3, true) == MS_NONE, "another source (AUX): nothing");
    // an add-on's own music holds the sound (plugin-api.md 7.3: "sound on=1", BoomboxCE 2026-12-19): the wheel's
    // up / down to it (media.key), not to our stopped list or the media source
    Check(MediaStepWhat(false, false, false, true, 7, true) == MS_ADDON, "the add-on's music: its track");
    Check(MediaStepWhat(false, true, false, true, 7, true) == MS_MUSIC, "our music playing after it: ours");
    Check(MediaStepWhat(true, false, false, true, 7, true) == MS_NET, "the internet radio on after it: its station");
    Check(MediaStepWhat(false, false, true, true, 7, true) == MS_VIDEO, "a video open: the video");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
