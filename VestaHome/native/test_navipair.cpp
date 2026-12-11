// test_navipair.cpp - navipair.h: Android Auto and OSMapsCE, the question when both would run (test_navipair.bat).
#include <stdio.h>
#include "navipair.h"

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
    Check(NaviPairAsk(NPE_OSM_START, true, false) == NP_ASK_OSM, "OSMapsCE asked for during AA's session: asked");
    Check(NaviPairAsk(NPE_OSM_START, false, false) == NP_NONE, "OSMapsCE asked for, no session: no question");
    Check(NaviPairAsk(NPE_OSM_START, true, true) == NP_NONE, "OSMapsCE already running: raised, no question");
    Check(NaviPairAsk(NPE_AA_START, true, true) == NP_ASK_AA, "AA's session came with OSMapsCE running: asked");
    Check(NaviPairAsk(NPE_AA_START, true, false) == NP_NONE, "AA's session came, no OSMapsCE: no question");
    Check(NaviPairAsk(99, true, true) == NP_NONE, "an unknown event: no question");

    Check(NaviPairAnswer(NP_ASK_OSM, NPC_FIRST) == (NPA_HOLD_AA | NPA_RUN_OSM), "«Закрыть AA»: AA held, OSMapsCE runs");
    Check(NaviPairAnswer(NP_ASK_OSM, NPC_SECOND) == NPA_RUN_OSM, "«Открыть вместе»: OSMapsCE runs, AA stays");
    Check(NaviPairAnswer(NP_ASK_OSM, NPC_CANCEL) == 0, "OSM's question cancelled: nothing");
    Check(NaviPairAnswer(NP_ASK_AA, NPC_FIRST) == (NPA_HOLD_AA | NPA_FRONT_OSM),
          "«Отключить AA»: AA held, OSMapsCE in front again");
    Check(NaviPairAnswer(NP_ASK_AA, NPC_SECOND) == (NPA_CLOSE_OSM | NPA_FRONT_AA),
          "«Закрыть OSM»: OSMapsCE closed, AA's screen");
    Check(NaviPairAnswer(NP_ASK_AA, NPC_CANCEL) == NPA_FRONT_OSM, "«Оставить оба» (or back): OSMapsCE in front");
    Check(NaviPairAnswer(NP_NONE, NPC_FIRST) == 0, "no question: nothing");

    Check(NaviPairFree(true, false, true, 5000), "AA held, OSMapsCE seen and gone: AA let go");
    Check(!NaviPairFree(true, true, true, 5000), "AA held, OSMapsCE still there: held");
    Check(!NaviPairFree(false, false, true, 5000), "nothing held: nothing to let go");
    Check(!NaviPairFree(true, false, false, 5000), "OSMapsCE starting (not connected yet): held");
    Check(!NaviPairFree(true, false, false, NP_START_MS), "OSMapsCE starting, its whole minute: held");
    Check(NaviPairFree(true, false, false, NP_START_MS + 1), "OSMapsCE never came in a minute: AA let go");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
