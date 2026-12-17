// obdtake.h - VestaHome: the OBD adapter's answer to one of the poll's questions into ObdInfo (obd.h). Its own poll's,
// and the add-on's questions' while VestaTrip holds the adapter (vobdgw.h; the user 2026-12-08: "VT и виджет должны
// брать данные с кан, а недостающие, если есть, с ОБД" - the adapter lent to VestaTrip beside the CAN module, the
// car widget's values kept fresh by its answers). Pure.
#ifndef VESTA_OBDTAKE_H
#define VESTA_OBDTAKE_H

struct ObdInfo;

enum { kObdPolls = 11 };
extern const char* const kObdPoll[kObdPolls];   // the poll's questions in order: "010C" ... "ATRV" ... "0101"

// The answer r (the adapter's text, the headers on or off) to the question cmd: its value into o (not in r: none -
// -1, the temperatures -1000, the voltage ""); false - cmd not one of the poll's (o as it was)
bool ObdTake(ObdInfo* o, const char* cmd, const char* r);
// The bytes after want ("410C") in r, the spaces off: their count (at most maxN) into v
int  ObdPidBytes(const char* r, const char* want, int* v, int maxN);

// The adapter silent: that many empty answers in a row (each waited up to 3 s) - the link taken as lost, connected anew
// (the HU 2026-12-16: the phone pushed in by Android Auto, the adapter mute; 4 min of empty answers until the port closed,
// VestaTrip's source blinking every 10 s)
enum { kObdQuietMax = 6 };
// One answer r counted: run - the empty ones in a row so far (any text, "NO DATA" too, starts it anew); true - silent
bool ObdQuiet(int* run, const char* r);

// The ECU asleep (the ignition off; vhcan21 2026-12-16: each question "SEARCHING... UNABLE TO CONNECT" for 4-5 s, the
// adapter lent to VestaTrip and taken back every 10 s, the user 2026-12-17: "сделай"): a whole round of the poll with no value
// answered. Then not lent; one question every kObdSleepProbeMs, waited kObdSleepWaitMs (the search ends by itself)
enum { kObdSleepProbeMs = 20000, kObdSleepWaitMs = 10000 };
// r answers the mode-01 question cmd ("010C") with its value ("41 0C ...", the headers on or off)
bool ObdSpoke(const char* cmd, const char* r);

#endif
