// apchan.h - the unit's access point on the freest of the channels 1 / 6 / 11 (the user 2026-12-24: Android Auto over
// Wi-Fi stuttered, the access point always on 6 among some 36 networks). From the client's last scan.
#ifndef APCHAN_H
#define APCHAN_H

enum { kApChannel = 6,         // the firmware's; with nothing seen too
       kApFaint = -95 };       // dBm: a network this weak does not disturb
static const int kApTry[3] = { kApChannel, 1, 11 };   // (alike - the first)

struct ApScan {
    int load[3];   // the neighbours' weight on each of kApTry
};

// A neighbour's access point: the stronger and the nearer in channels (20 MHz: under 5 apart), the heavier
inline void ApScanAdd(ApScan* s, int ch, int rssi)
{
    if (ch < 1 || ch > 14 || rssi <= kApFaint)
        return;
    for (int i = 0; i < 3; i++) {
        int d = ch > kApTry[i] ? ch - kApTry[i] : kApTry[i] - ch;
        if (d < 5)
            s->load[i] += (rssi - kApFaint) * (5 - d);
    }
}

inline int ApChannelPick(const ApScan& s)
{
    int best = 0;
    for (int i = 1; i < 3; i++)
        if (s.load[i] < s.load[best])
            best = i;
    return kApTry[best];
}

#endif
