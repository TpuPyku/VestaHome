// navipair.h - Android Auto and OSMapsCE together (the user 2026-12-11: two navigators share the unit's memory, together
// they are slow - OSMapsCE may not even start): asked which one goes. OSMapsCE asked for while AA's session runs -
// "close Android Auto?"; AA's session comes while OSMapsCE runs - "close OSM?". AA closed = held (VestaAuto's
// "aa.hold on=1": no session, the phone not taken) until OSMapsCE is gone. Plain functions, tested by test_navipair.
#ifndef NAVIPAIR_H
#define NAVIPAIR_H

enum { NPE_OSM_START, NPE_AA_START };   // the event
enum { NP_NONE, NP_ASK_OSM, NP_ASK_AA };   // the question shown
enum { NPC_CANCEL, NPC_FIRST, NPC_SECOND };   // the answer: back / the sheet's first / second choice
enum { NPA_HOLD_AA = 1, NPA_RUN_OSM = 2, NPA_CLOSE_OSM = 4, NPA_FRONT_OSM = 8, NPA_FRONT_AA = 16 };   // what is done

// The question for an event (aa: AA's session runs; osm: OSMapsCE runs)
inline int NaviPairAsk(int event, bool aa, bool osm)
{
    if (event == NPE_OSM_START)
        return aa && !osm ? NP_ASK_OSM : NP_NONE;
    return event == NPE_AA_START && osm ? NP_ASK_AA : NP_NONE;
}

// What an answer does. OSM's question: «Закрыть AA» / «Открыть вместе» / back - not opened. AA's: «Отключить AA» /
// «Закрыть OSM» / «Оставить оба» or back - OSMapsCE in front again.
inline int NaviPairAnswer(int ask, int choice)
{
    static const int kOsm[3] = { 0, NPA_HOLD_AA | NPA_RUN_OSM, NPA_RUN_OSM };
    static const int kAa[3] = { NPA_FRONT_OSM, NPA_HOLD_AA | NPA_FRONT_OSM, NPA_CLOSE_OSM | NPA_FRONT_AA };
    return ask == NP_ASK_OSM ? kOsm[choice] : ask == NP_ASK_AA ? kAa[choice] : 0;
}

enum { NP_START_MS = 60000 };   // OSMapsCE's start, until it says hello (the unit: up to ~20 s)

// AA held and OSMapsCE gone (seen since the hold, or never came in a minute): let go - its phone taken again
inline bool NaviPairFree(bool held, bool osm, bool seen, unsigned waitedMs)
{
    return held && !osm && (seen || waitedMs > NP_START_MS);
}

#endif
