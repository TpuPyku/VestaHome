// test_obdtake.cpp - the poll's answers into ObdInfo (obdtake.cpp) on the PC (test_obdtake.bat).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "obdinfo.h"
#include "obdtake.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

static void Clean(ObdInfo* o)
{
    memset(o, 0, sizeof(*o));
    o->rpm = o->speed = o->coolant = o->load = o->throttle = o->fuel = o->maf100 = 77;
    o->intake = o->ambient = 77;
    o->mil = o->dtcs = 77;
}

static void Values()
{
    ObdInfo o;
    Clean(&o);
    Check(ObdTake(&o, "010C", "41 0C 0D 44") && o.rpm == 849, "revs: (A x 256 + B) / 4");
    Check(ObdTake(&o, "010D", "41 0D 32") && o.speed == 50, "speed: A");
    Check(ObdTake(&o, "0105", "41 05 8D") && o.coolant == 101, "coolant: A - 40");
    Check(ObdTake(&o, "0104", "41 04 FF") && o.load == 100, "load: A x 100 / 255");
    Check(ObdTake(&o, "0111", "41 11 80") && o.throttle == 50, "throttle: A x 100 / 255");
    Check(ObdTake(&o, "010F", "41 0F 1E") && o.intake == -10, "intake: A - 40, below 0");
    Check(ObdTake(&o, "0146", "41 46 3C") && o.ambient == 20, "outside: A - 40");
    Check(ObdTake(&o, "012F", "41 2F 33") && o.fuel == 20, "tank: A x 100 / 255");
    Check(ObdTake(&o, "0110", "41 10 01 0D") && o.maf100 == 269, "air flow: A x 256 + B");
    Check(ObdTake(&o, "0101", "41 01 83 07 65 00") && o.mil == 1 && o.dtcs == 3, "0101: the lamp, the codes");
    Check(ObdTake(&o, "0101", "41 01 02 07 65 00") && o.mil == 0 && o.dtcs == 2, "0101: the lamp off");
    Check(ObdTake(&o, "ATRV", "13.9V") && !wcscmp(o.volt, L"13.9V"), "ATRV: its text");
}

static void Headers()   // the add-on's questions' answers come with the headers on (vobdgw.h)
{
    ObdInfo o;
    Clean(&o);
    Check(ObdTake(&o, "010C", "7E8 04 41 0C 0D 44") && o.rpm == 849, "headers: the revs");
    Check(ObdTake(&o, "0105", "7E8 03 41 05 8D AA AA AA AA") && o.coolant == 101, "headers: the coolant");
    Check(ObdTake(&o, "0110", "SEARCHING...\r7E8 04 41 10 01 0D") && o.maf100 == 269, "headers: after SEARCHING");
}

static void NoAnswer()
{
    ObdInfo o;
    Clean(&o);
    Check(ObdTake(&o, "010C", "NO DATA") && o.rpm == -1, "revs: no answer -1");
    Check(ObdTake(&o, "010C", "41 0C 0D") && o.rpm == -1, "revs: one byte - -1");
    Check(ObdTake(&o, "010D", "7F 01 12") && o.speed == -1, "speed: refused -1");
    Check(ObdTake(&o, "0105", "NO DATA") && o.coolant == -1, "coolant: none -1");
    Check(ObdTake(&o, "0104", "NO DATA") && o.load == -1, "load: none -1");
    Check(ObdTake(&o, "0111", "NO DATA") && o.throttle == -1, "throttle: none -1");
    Check(ObdTake(&o, "012F", "7F 01 12") && o.fuel == -1, "tank: none -1");
    Check(ObdTake(&o, "010F", "NO DATA") && o.intake == -1000, "intake: none -1000");
    Check(ObdTake(&o, "0146", "7F 01 12") && o.ambient == -1000, "outside: none -1000");
    Check(ObdTake(&o, "0110", "41 10 01") && o.maf100 == -1, "air flow: one byte - -1");
    Check(ObdTake(&o, "0101", "NO DATA") && o.mil == -1 && o.dtcs == -1, "0101: none");
    Check(ObdTake(&o, "ATRV", "?") && !o.volt[0], "ATRV: ? - none");
    Check(ObdTake(&o, "ATRV", "") && !o.volt[0], "ATRV: nothing - none");
    Check(ObdTake(&o, "ATRV", "12345678901234V") && wcslen(o.volt) == 10, "ATRV: 10 signs at most");
}

static void Others()
{
    ObdInfo o;
    Clean(&o);
    Check(!ObdTake(&o, "0100", "41 00 BE 1F B8 11"), "not the poll's: false");
    Check(!ObdTake(&o, "2103", "61 03 00"), "the CVT's: false");
    Check(o.rpm == 77 && o.speed == 77 && o.mil == 77, "not the poll's: nothing changed");
    Check(kObdPolls == 11 && !strcmp(kObdPoll[0], "010C") && !strcmp(kObdPoll[3], "ATRV") &&
          !strcmp(kObdPoll[10], "0101"), "the poll's questions in order");
    for (int i = 0; i < kObdPolls; i++)
        Check(ObdTake(&o, kObdPoll[i], "NO DATA"), "each poll's question taken");
}

static void Quiet()   // the adapter silent (HU 2026-12-16: 4 min of empty answers until the port closed)
{
    int run = 0;
    bool silent = false;
    for (int i = 1; i < kObdQuietMax; i++)
        silent = silent || ObdQuiet(&run, "");
    Check(!silent && run == kObdQuietMax - 1, "fewer empty answers in a row: not silent yet");
    Check(ObdQuiet(&run, ""), "kObdQuietMax empty answers in a row: silent");
    run = kObdQuietMax - 1;
    Check(!ObdQuiet(&run, "NO DATA") && run == 0, "any answer (NO DATA too): alive, the run anew");
    run = kObdQuietMax - 1;
    Check(!ObdQuiet(&run, "?") && run == 0, "\"?\" is an answer");
    Check(kObdQuietMax >= 4 && kObdQuietMax <= 8, "a few questions (3 s each), not minutes");
}

static void Spoke()   // the ECU awake: a mode-01 question answered with its value (the ignition off: none)
{
    Check(ObdSpoke("010C", "41 0C 0D 44"), "spoke: the revs");
    Check(ObdSpoke("0100", "SEARCHING... 41 00 BE 3F A8 13"), "spoke: after SEARCHING");
    Check(ObdSpoke("010D", "7E8 03 41 0D 32"), "spoke: with the headers");
    Check(!ObdSpoke("010C", "SEARCHING... UNABLE TO CONNECT"), "asleep: UNABLE TO CONNECT");
    Check(!ObdSpoke("010D", "STOPPED"), "asleep: STOPPED");
    Check(!ObdSpoke("010C", "NO DATA"), "asleep: NO DATA");
    Check(!ObdSpoke("010C", ""), "asleep: nothing");
    Check(!ObdSpoke("010C", "41 0D 32"), "another PID's answer is not this one's");
    Check(!ObdSpoke("ATRV", "12.1V"), "the adapter's voltage is not the ECU");
    Check(!ObdSpoke("0902", "49 02 01 58"), "only mode 01");
    Check(!ObdSpoke("0902", "41 02 33"), "only mode 01: not its look-alike");
    Check(!ObdSpoke("01", "41"), "a cut question");
    Check(kObdSleepProbeMs >= 10000 && kObdSleepWaitMs > 5000, "asleep: rare, and the search (4-5 s) waited out");
}

int main()
{
    Values();
    Headers();
    NoAnswer();
    Others();
    Quiet();
    Spoke();
    printf("test_obdtake: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
