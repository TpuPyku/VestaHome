// camdelay.h - the rear camera shown a moment late (the user 2026-12-25: a tester's gearbox has its lever pass "R" on the
// way out of "P" and back - each time a second of the camera). Nothing on the unit names the gear without OBD or CAN:
// it sees the reverse wire alone. "Auto" goes by it: a lever that only passes gives a reverse shorter than kCamPassMs;
// kCamPassOn such ones of the last kCamPasses - the delay on, kCamPassOff or fewer - off. A manual gearbox has next to
// none of them. The delay is as long as what counts as a pass: a pass is never shown then. Pure.
#pragma once

enum { CD_AUTO, CD_NONE, CD_1S, CD_2S, CD_COUNT };
enum { kCamPassMs = 1500, kCamPasses = 12, kCamPassOn = 4, kCamPassOff = 1 };

struct CamDelay {
    unsigned      bits;     // the last kCamPasses reverses, the newest at bit 0: 1 - a pass
    bool          on;       // "auto": this car's lever passes "R"
    bool          rev;      // in reverse now
    unsigned long since;    // ... since when
};

inline int CamPassCount(unsigned bits)
{
    int n = 0;
    for (; bits; bits >>= 1)
        n += bits & 1;
    return n;
}

inline bool CamPassOnNow(unsigned bits, bool was)
{
    int n = CamPassCount(bits);
    return n >= kCamPassOn || (was && n > kCamPassOff);
}

inline void CamDelayInit(CamDelay* d, unsigned bits)   // the reverses kept (VestaHome.ini)
{
    d->bits = bits & ((1u << kCamPasses) - 1);
    d->on = CamPassOnNow(d->bits, false);
    d->rev = false;
    d->since = 0;
}

inline unsigned long CamDelayMs(const CamDelay* d, int mode)
{
    return mode == CD_1S ? 1000 : mode == CD_2S ? 2000 : mode == CD_AUTO && d->on ? kCamPassMs : 0;
}

// The reverse at now: true - the camera to be shown
inline bool CamDelayShow(const CamDelay* d, int mode, unsigned long now)
{
    return d->rev && now - d->since >= CamDelayMs(d, mode);
}

// The reverse wire's state: a reverse over is put to the others. True - the bits to be kept in the ini (the flash
// wears: only a pass that brings the delay nearer, and the delay turning on or off)
inline bool CamDelayStep(CamDelay* d, bool rev, unsigned long now)
{
    if (rev == d->rev)
        return false;
    d->rev = rev;
    if (rev) {
        d->since = now;
        return false;
    }
    bool pass = now - d->since < (unsigned long)kCamPassMs, was = d->on;
    d->bits = (d->bits << 1 | (pass ? 1 : 0)) & ((1u << kCamPasses) - 1);
    d->on = CamPassOnNow(d->bits, was);
    return d->on != was || (pass && !was);
}
