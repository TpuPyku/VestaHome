// alertpop.h - the warnings' and the troubles' window over everything (the user 2026-12-25: "предупреждения и тем более
// ошибки лучше сразу выводить popup'ом и звуком бьющегося стекла"): which one is shown, for how long, what is said
// twice. One at a time, the others wait; not over the rear camera nor in the dark (the caller: blocked) - their time
// does not run then. Pure: the caller draws and plays.
#pragma once
#include <wchar.h>
#include <string.h>

enum { kAlertQ = 4, kAlertMs = 12000,   // shown so long
       kAlertSameMs = 60000,            // the same thing told again within it (VestaHome's adapter and VestaTrip read
                                        //   the same codes): the first one's words changed, no second sound
       kAlertGlassMs = 3000 };          // the glass not over itself

struct AlertMsg {
    wchar_t title[64];
    wchar_t text[200];
    wchar_t kind[16];   // what it is about ("dtc"; "" - only itself)
    wchar_t id[24];     // the add-on's own name for it, told back with the tap
    int     plug;       // the add-on, -1 VestaHome itself
    bool    error;      // a trouble (red), else a warning (amber)
};

struct AlertPop {
    AlertMsg      m[kAlertQ];   // m[0] shown or next
    int           n;
    bool          shown;
    unsigned long at;           // shown since
    wchar_t       lastKind[16];
    unsigned long lastAt;
    bool          glassed;
    unsigned long glassAt;
};

enum { AP_DROPPED, AP_CHANGED, AP_ADDED };   // changed: the shown one's or a waiting one's words

inline void AlertInit(AlertPop* p)
{
    memset(p, 0, sizeof(*p));
}

inline int AlertFind(const AlertPop* p, const wchar_t* kind)   // one of this kind in the queue, -1 none
{
    for (int i = 0; kind[0] && i < p->n; i++)
        if (!wcscmp(p->m[i].kind, kind))
            return i;
    return -1;
}

inline int AlertPush(AlertPop* p, const AlertMsg* a, unsigned long now)
{
    int k = AlertFind(p, a->kind);
    bool same = a->kind[0] && !wcscmp(p->lastKind, a->kind) && now - p->lastAt < (unsigned long)kAlertSameMs;
    if (same && a->plug < 0)
        return AP_DROPPED;   // (ours says less than an add-on's)
    if (k >= 0)
        p->m[k] = *a;
    if (k >= 0 || p->n == kAlertQ)
        return k >= 0 ? AP_CHANGED : AP_DROPPED;
    p->m[p->n++] = *a;
    wcscpy(p->lastKind, a->kind);
    p->lastAt = now;
    return AP_ADDED;
}

inline bool AlertGlass(AlertPop* p, unsigned long now)   // the glass to be played for one just added
{
    if (p->glassed && now - p->glassAt < (unsigned long)kAlertGlassMs)
        return false;
    p->glassed = true;
    p->glassAt = now;
    return true;
}

inline void AlertClose(AlertPop* p)   // the shown one's end (its time, a tap)
{
    if (!p->n)
        return;
    memmove(p->m, p->m + 1, (--p->n) * sizeof(p->m[0]));
    p->shown = false;
}

// Often: true - m[0]'s window to be on the screen now (shown: AlertPop.at its start), false - none
inline bool AlertStep(AlertPop* p, bool blocked, unsigned long now)
{
    if (blocked) {
        p->shown = false;   // (shown again from the start after it)
        return false;
    }
    if (p->shown && now - p->at >= (unsigned long)kAlertMs)
        AlertClose(p);
    if (p->n && !p->shown) {
        p->shown = true;
        p->at = now;
    }
    return p->n > 0;
}
