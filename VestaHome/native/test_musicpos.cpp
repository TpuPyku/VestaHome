// test_musicpos.cpp - musicpos.h: the music's place in its track kept over a restart (test_musicpos.bat).
#include <stdio.h>
#include "musicpos.h"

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
    // paused (by the user, or the radio / Bluetooth taking over): the place written at once, a long track or a short one
    Check(MusicPosSave(false, 1234, 0, 3600), "pause: written");
    Check(MusicPosSave(false, 65, 60, 200), "pause: a short track too");
    Check(!MusicPosSave(false, 1234, 1234, 3600), "pause: written already - not again");
    Check(!MusicPosSave(false, 1235, 1234, 3600), "pause: a second off - not again");
    Check(MusicPosSave(false, 1236, 1234, 3600), "pause: two seconds off - written");
    Check(MusicPosSave(false, 0, 30, 3600), "pause: back to the start - written");
    // playing: a long track (an audiobook) every minute it goes, a short one never (the flash)
    Check(!MusicPosSave(true, 59, 0, 3600), "play: under a minute - not yet");
    Check(MusicPosSave(true, 60, 0, 3600), "play: a minute - written");
    Check(MusicPosSave(true, 100, 400, 3600), "play: wound back a minute or more - written");
    Check(!MusicPosSave(true, 341, 400, 3600), "play: wound back under a minute - not yet");
    Check(!MusicPosSave(true, 250, 0, kMusicPosLong - 1), "play: a short track - never");
    Check(MusicPosSave(true, 250, 0, kMusicPosLong), "play: a long track from 5 min");
    Check(!MusicPosSave(true, 250, 0, 0), "play: length not known - never");
    // the start: from the place, unless it is the very end (the next track then) or nothing
    Check(MusicPosStart(1234, 3600) == 1234, "start: the place");
    Check(MusicPosStart(0, 3600) == 0 && MusicPosStart(-5, 3600) == 0, "start: none - the start");
    Check(MusicPosStart(3596, 3600) == 0 && MusicPosStart(3600, 3600) == 0, "start: the last 5 s - the start");
    Check(MusicPosStart(3594, 3600) == 3594, "start: before the last 5 s - the place");
    Check(MusicPosStart(30, 0) == 0, "start: length not known - the start");
    Check(MusicPosStart(3595, 3600) == 0, "start: just 5 s before the end - the start");
    Check(MusicPosStart(1, 3600) == 1, "start: the first second - the place");
    Check(MusicPosSave(true, 360, 300, 300), "playing: just 5 min long - written");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
