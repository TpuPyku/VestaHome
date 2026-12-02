// btkick.h: when the phone's music sink is shaken (BT_CMD_AUDIOKICK) - after the start's play and after a reverse,
// once the stream is live and Bluetooth is the source, never in a call; given up after kBtKickWaitMs.
#include "btkick.h"
#include <stdio.h>
#include <string.h>

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

// BtKickDue, case by case: the reasons armed (at most two, the later replaces), then the ticks in order
struct Tick { DWORD now; int av; DWORD avAge; int src; bool call; int due; const char* what; };
struct Case { int why1; DWORD at1; int why2; DWORD at2; Tick t[6]; };

static const Case kCases[] = {
    { BTK_NONE, 0, BTK_NONE, 0, {
        { 5000, 2, 9000, 9, false, 0, "nothing asked - no shake, the stream live or not" } } },
    // the field log VL6 (2026-12-02): the start's play at 11:46:30, the phone 1 -> 2 at 11:46:33
    { BTK_START, 10000, BTK_NONE, 0, {
        { 11000, 1, 5000, 9, false, 0, "A2DP connected, not streaming - waits" },
        { 13000, 2, 0, 9, false, 0, "streaming this very moment - waits for it to settle" },
        { 14000, 2, 1499, 9, false, 0, "1.499 s live - waits" },
        { 14500, 2, 1500, 9, false, BTK_START, "1.5 s live - settled - shaken, the start's" },
        { 15500, 2, 9000, 9, false, 0, "once only" } } },
    { BTK_REVERSE, 1000, BTK_NONE, 0, {
        { 2000, 2, 60000, 9, false, BTK_REVERSE, "a reverse ended, the stream long live - at once" } } },
    { BTK_REVERSE, 1000, BTK_NONE, 0, {
        { 2000, 2, 60000, 0, false, 0, "the radio is the source - waits" },
        { 3000, 2, 60000, 9, false, BTK_REVERSE, "Bluetooth the source again - shaken" } } },
    { BTK_REVERSE, 1000, BTK_NONE, 0, {
        { 2000, 2, 60000, 9, true, 0, "in a call - waits" },
        { 3000, 2, 60000, 9, false, BTK_REVERSE, "the call over - shaken" } } },
    { BTK_START, 1000, BTK_NONE, 0, {
        { 31000, 1, 0, 9, false, 0, "30 s - still waits" },
        { 31001, 1, 0, 9, false, -BTK_START, "past 30 s - given up, its reason" },
        { 32000, 2, 60000, 9, false, 0, "given up - nothing more" } } },
    { BTK_START, 1000, BTK_REVERSE, 25000, {
        { 40000, 1, 0, 9, false, 0, "the later reason's bound counts" },
        { 41000, 2, 60000, 9, false, BTK_REVERSE, "one shake, the later reason" } } },
    { BTK_REVERSE, 0xFFFFF000, BTK_NONE, 0, {
        { 0x1000, 1, 0, 9, false, 0, "GetTickCount wrapped - 8 s, not given up" } } },
};

static void TestDue()
{
    for (int c = 0; c < (int)(sizeof(kCases) / sizeof(kCases[0])); c++) {
        const Case& cs = kCases[c];
        BtKick k = { BTK_NONE, 0 };
        if (cs.why1)
            BtKickArm(&k, cs.why1, cs.at1);
        if (cs.why2)
            BtKickArm(&k, cs.why2, cs.at2);
        for (int i = 0; i < 6 && cs.t[i].what; i++) {
            const Tick& t = cs.t[i];
            Check(BtKickDue(&k, t.now, t.av, t.avAge, t.src, t.call) == t.due, t.what);
        }
    }
}

static BtState Phone(int av, DWORD avTick, int playing)
{
    BtState bt;
    memset(&bt, 0, sizeof(bt));
    bt.av = av;
    bt.avTick = avTick;
    bt.playing = playing;
    return bt;
}

// The proxy's state as VestaHome reads it, and the log line
static void TestStep()
{
    BtKick k = { BTK_NONE, 0 };
    wchar_t line[160];
    BtState bt = Phone(2, 1000, 1);
    BtKickArm(&k, BTK_START, 2000);
    Check(!BtKickStep(&k, 5000, false, &bt, 9, line, 160) && !line[0], "no proxy - nothing, no line");
    Check(BtKickStep(&k, 5000, true, &bt, 9, line, 160), "the stream live 4 s - shaken");
    Check(!wcscmp(line, L"BT-звук: встряска (причина: запуск): телефон 2/1, источник 9, звонок 0"), "its line");
    Check(!BtKickStep(&k, 6000, true, &bt, 9, line, 160) && !line[0], "once only, no more lines");

    BtKickArm(&k, BTK_REVERSE, 2000);
    bt.call[1] = BT_CALL_ACTIVE;
    Check(!BtKickStep(&k, 3000, true, &bt, 9, line, 160) && !line[0], "a call on the second line - waits");
    bt.call[1] = BT_CALL_NONE;
    bt.call[0] = BT_CALL_INCOMING;
    Check(!BtKickStep(&k, 3000, true, &bt, 9, line, 160), "a call ringing on the first - waits");
    bt.call[0] = BT_CALL_NONE;
    bt.hfAudio = 1;
    Check(!BtKickStep(&k, 3000, true, &bt, 9, line, 160), "the hands-free sound on (the assistant) - waits");
    Check(!BtKickStep(&k, 32001, true, &bt, 9, line, 160), "past 30 s - no shake");
    Check(!wcscmp(line, L"BT-звук: встряски не было за 30 с (причина: задний ход): телефон 2/1, источник 9, "
                        L"звонок 1"), "the giving up's line");
    bt.hfAudio = 0;
    BtKickArm(&k, BTK_REVERSE, 40000);
    Check(!BtKickStep(&k, 41000, true, &bt, 0, line, 160) && !line[0], "the radio the source - waits, no line");
    bt.hfAudio = 2;
    Check(BtKickStep(&k, 42000, true, &bt, 9, line, 160), "the hands-free sound in another state - no call");
    bt = Phone(2, 41000, 1);
    BtKickArm(&k, BTK_REVERSE, 41000);
    Check(!BtKickStep(&k, 42499, true, &bt, 9, line, 160), "streaming since 1.499 s by the proxy's tick - waits");
    Check(BtKickStep(&k, 42500, true, &bt, 9, line, 160), "since 1.5 s - shaken");
    bt = Phone(1, 0, 2);
    BtKickArm(&k, BTK_START, 50000);
    Check(!BtKickStep(&k, 80001, true, &bt, 9, line, 160) &&
          !wcscmp(line, L"BT-звук: встряски не было за 30 с (причина: запуск): телефон 1/2, источник 9, звонок 0"),
          "the start's play, the stream never live - given up, the start's line");
    bt = Phone(2, 41000, 1);
    wchar_t cut[20];
    BtKickArm(&k, BTK_REVERSE, 41000);
    Check(BtKickStep(&k, 42500, true, &bt, 9, cut, 20) && wcslen(cut) == 19, "a short buffer - cut, ended");
}

int main()
{
    TestStep();
    TestDue();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
