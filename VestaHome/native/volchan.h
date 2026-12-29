// volchan.h - which volume the top bar and the volume's window show (users 2026-12-29: in a call the level of what played
// before it). The MCU tells each channel's level apart, 0x3101 00 <channel> <level>: 0 the source playing, 1 the phone
// (every ring and call, each step of the knob in it - 108 calls in the logs), 0 again as the call ends.
#pragma once

enum { kVolSource = 0, kVolPhone = 1 };
enum { kVolSrcPhone = 0x100 };   // the "source" told for the phone's level (the MCU's own are below)

struct VolChan {
    int  phone;     // the phone's level, -1 not told yet
    bool inPhone;   // the last level told was the phone's
};

// A level from the MCU; true: what is shown may change (the other channel, or the phone's level turned)
inline bool VolChanTake(VolChan* c, int channel, int level)
{
    if (channel != kVolSource && channel != kVolPhone)
        return false;   // (the navigator's 2, the start's 9, the traffic announcements' 10)
    bool phone = channel == kVolPhone, changed = phone != c->inPhone || (phone && level != c->phone);
    c->inPhone = phone;
    if (phone)
        c->phone = level;
    return changed;
}

// The phone's level is the one to show. btKnown: the phone's state is told; call: a call there; onPhone: its sound given
// to the phone itself. The MCU does not always end the channel then (2026-12-10: the radio went on for ten minutes).
inline bool VolChanPhone(const VolChan& c, bool btKnown, bool call, bool onPhone)
{
    return c.inPhone && c.phone >= 0 && (!btKnown || (call && !onPhone));
}
