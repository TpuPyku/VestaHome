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

#endif
