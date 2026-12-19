// mediastep.h - what the wheel's up / down (and the panel's phone / hang-up keys outside a call) switch: the source
// playing, ours first. Plain function, tested by test_mediastep.
#ifndef MEDIASTEP_H
#define MEDIASTEP_H

enum { MS_NONE, MS_NET, MS_MUSIC, MS_VIDEO, MS_BT, MS_RADIO, MS_ADDON };

// net - the internet radio on; music - our music playing; video - a video open (playing or paused); src - the MCU's
// source (0 radio, 7 media, 9 the phone's music); list - our music has a list. Media with our list stopped (its end
// reached with the repeat off, VL13 2026-12-13: the up did nothing) - its track switched too. addon - an add-on's own
// music holds the sound (plugin-api.md 7.3; BoomboxCE 2026-12-19): its track (media.key), unless ours plays after it.
static int MediaStepWhat(bool net, bool music, bool video, bool addon, int src, bool list)
{
    if (net)
        return MS_NET;
    if (music)
        return MS_MUSIC;
    if (video)
        return MS_VIDEO;
    if (addon)
        return MS_ADDON;
    if (src == 9)
        return MS_BT;
    if (src == 0)
        return MS_RADIO;
    return src == 7 && list ? MS_MUSIC : MS_NONE;
}

#endif
