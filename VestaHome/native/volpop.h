// volpop.h - the volume's small window by itself (the user 2026-12-25): the level or the mute changed (the knob, the
// wheel) while VestaHome's top bar, which shows both, is not on the screen - the saver, a full-screen picture, another
// program in front. Over VestaHome's own screens never (the user 2026-11-04).
#pragma once

enum { kVolPopMs = 2500,        // closed that long after the last change
       kVolPopSrcMs = 1500 };   // a level that comes with a new source is that source's own, nobody turned it

struct VolPop {
    int           vol, mute, src;   // the last seen
    unsigned long srcTick;          // the source changed then
    bool          known;            // vol, mute, src are there
};

// The MCU's news: vol, mute, src now; quiet - no window now whatever changed (the start, the bar seen, the rear
// camera, the dark saver). True: the window to be shown (or kept).
inline bool VolPopStep(VolPop* p, int vol, int mute, int src, bool quiet, unsigned long now)
{
    bool first = !p->known, moved = vol != p->vol || mute != p->mute;
    if (first || src != p->src)
        p->srcTick = now;
    bool own = now - p->srcTick < (unsigned long)kVolPopSrcMs;
    p->vol = vol;
    p->mute = mute;
    p->src = src;
    p->known = true;
    return !first && moved && !own && !quiet;
}
