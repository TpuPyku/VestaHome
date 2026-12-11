// vhlog.h - VestaHome's events log VestaHome_<boot>[_<date>].log and the switch of all our logs (vhlog.cpp). The
// lowest module: the shell and the modules (camwin.cpp, weather.cpp...) include it, it includes none of them.
#pragma once
#include <windows.h>

// At the start, before any line: exeDir - the exe's folder with its trailing '\' (the PC's flag and log are there),
// the switch read. A VLog before it writes nothing.
void VLogInit(const wchar_t* exeDir);
void VLog(const wchar_t* fmt, ...);   // a line of the log (nothing while the logs are off); any thread
bool VLogsOn();                       // the logs on (the switch, the flag \SDMMC\VestaLogs.on; it may be seen late)
void VLogsSet(bool on);               // switched by the user ("Диагностика -> Журналы"): the flag written or deleted

// A flag file (its being there says it), flushed; false - not written (the logs' switch, the CAN panel's flags)
bool FlagWrite(const wchar_t* p);
