// logflag.h: the logs' switch (\SDMMC\VestaLogs.on) looked at again while it is not there early in a run (the user
// 2026-12-08: the logs stopped on the tester's unit - might \SDMMC be mounted after VestaHome's start? VestaHome read
// the flag once; the proxies, VestaStub and the add-ons look at every line or every 10 s). Not there at the start:
// looked at every kLogFlagEveryMs for the first kLogFlagForMs after the unit's boot; once there - on (switched off by the user:
// LogsSet). Pure, header only (test_logflag).
#ifndef LOGFLAG_H
#define LOGFLAG_H

#include <windows.h>

enum { kLogFlagForMs = 120000, kLogFlagEveryMs = 5000 };

// Look at the flag again now? on - the logs on already; up - ms since the unit's boot (GetTickCount); last - up at the
// last look
inline bool LogFlagAgain(bool on, DWORD up, DWORD last)
{
    return !on && up < kLogFlagForMs && up - last >= kLogFlagEveryMs;
}

#endif
