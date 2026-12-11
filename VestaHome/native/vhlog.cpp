// vhlog.cpp - VestaHome's events log and the switch of all our logs (vhlog.h).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "vlogdir.h"   // VestaCore: logs only on the SD card / USB disk
#include "vlogfile.h"  // VestaCore: a log per boot (VestaHome_<boot>[_<date>].log)
#include "ramlog.h"    // the log in RAM while no card is there
#include "logflag.h"   // the switch looked at again early in a run
#include "vhlog.h"

// Events log VestaHome_<boot>[_<date>].log, one per boot of the unit (VestaCore vlogfile: the user 2026-12-02 - one file
// for all boots got lost in a failure; the last 30 kept) - on the unit only on the SD card / USB disk (VestaCore
// LogDir: VestaLogs folder), never the built-in flash; without a card the lines wait in RAM for one (ramlog.h). What
// happened just before a hang of the unit. Opened and closed for every line, so a reset keeps it; past kLogMax it
// becomes <its name>.old.log. Uptime first - the clock may jump.
static CRITICAL_SECTION s_logLock;
static bool s_ready;   // VLogInit done: the lock there
static const DWORD kLogMax = 1024 * 1024;
static wchar_t s_exeDir[MAX_PATH];

// All our logs on / off (Diagnostics -> Logs; the user 2026-11-16: off by default, was on): the flag
// \SDMMC\VestaLogs.on, written once when switched on (not a log) - the proxies, VestaStub and the add-ons read it
// too. PC: in the exe's folder.
static bool s_logsOn;

static void LogsOnPath(wchar_t* p)
{
#ifdef UNDER_CE
    wcscpy(p, L"\\SDMMC\\VestaLogs.on");
#else
    _snwprintf(p, MAX_PATH - 1, L"%sVestaLogs.on", s_exeDir);
    p[MAX_PATH - 1] = 0;
#endif
}

static bool LogsFlag()
{
    wchar_t p[MAX_PATH];
    LogsOnPath(p);
    return GetFileAttributes(p) != 0xFFFFFFFF;
}

void VLogInit(const wchar_t* exeDir)
{
    wcsncpy(s_exeDir, exeDir, MAX_PATH - 1);
    s_exeDir[MAX_PATH - 1] = 0;
    if (!s_ready)
        InitializeCriticalSection(&s_logLock);
    s_ready = true;
    s_logsOn = LogsFlag();
}

bool VLogsOn()
{
    return s_logsOn;
}

// A flag file (its being there says it), flushed: the unit writes lazily - the knob's reset 18 s after switching on
// lost the flag and the switch was off again after the restart (the tester 2026-11-27, vhcan5; VestaStub's counter
// 2026-11-08 the same). false - not written.
bool FlagWrite(const wchar_t* p)
{
    HANDLE h = CreateFile(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    bool kept = false;
    if (h != INVALID_HANDLE_VALUE) {
        DWORD w = 0;
        kept = WriteFile(h, "1", 1, &w, NULL) && w == 1 && FlushFileBuffers(h);
        CloseHandle(h);
    }
    return kept;
}

void VLogsSet(bool on)
{
    wchar_t p[MAX_PATH];
    LogsOnPath(p);
    if (on) {
        bool kept = FlagWrite(p);
        s_logsOn = true;
        VLog(kept ? L"журналы включены" : L"журналы включены, но флаг %s не записан (%u) - после перезапуска выключатся",
             p, (unsigned)GetLastError());
    } else {
        VLog(L"журналы выключены");
        s_logsOn = false;
        DeleteFile(p);
    }
}

// The logs on now (\SDMMC mounted late: the switch looked at again early in a run, logflag.h)
static bool LogsOnNow()
{
    static DWORD s_flagLast;
    if (LogFlagAgain(s_logsOn, GetTickCount(), s_flagLast)) {
        s_flagLast = GetTickCount();
        s_logsOn = LogsFlag();
    }
    return s_logsOn;
}

// The line "uptime HH:MM:SS text" CR LF in UTF-8 into buf; its bytes (0 - none)
static int LogLine(char* buf, int room, const wchar_t* fmt, va_list a)
{
    wchar_t s[400];
    _vsnwprintf(s, 399, fmt, a);
    s[399] = 0;
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t line[460];
    _snwprintf(line, 460, L"%6u %02u:%02u:%02u %s\r\n", (unsigned)(GetTickCount() / 1000), t.wHour, t.wMinute,
               t.wSecond, s);
    line[459] = 0;
    int n = WideCharToMultiByte(CP_UTF8, 0, line, -1, buf, room, NULL, NULL) - 1;
    return n > 0 ? n : 0;
}

// The log open for a line; past kLogMax into <its name>.old.log, a new one started (HU 2026-11-03: emptied at 256 KB,
// the OBD session lost with it). INVALID_HANDLE_VALUE - no card (no folder) or not opened.
static HANDLE LogOpen()
{
    wchar_t dir[MAX_PATH], path[MAX_PATH];
    if (!LogDir(dir, s_exeDir) || !VLogPath(dir, L"VestaHome", path))
        return INVALID_HANDLE_VALUE;
    HANDLE h = CreateFile(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE || GetFileSize(h, NULL) <= kLogMax)
        return h;
    CloseHandle(h);
    wchar_t old[MAX_PATH];
    wcscpy(old, path);
    wcscpy(old + wcslen(old) - 4, L".old.log");
    DeleteFile(old);
    MoveFile(path, old);
    return CreateFile(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL);
}

// The line appended to the log (under the lock)
static void LogWrite(const char* buf, int n)
{
    HANDLE h = LogOpen();
#ifdef UNDER_CE
    // no card (or it just went): the line waits in RAM (ramlog.h; the crash note of a card pulled included)
    static bool s_ramWaits = true;   // (a VestaHome before this one may have left lines there)
    if (h == INVALID_HANDLE_VALUE) {
        RamLogPut(L"\\Temp\\VestaHome.log", L"\\Temp\\VestaHome.old.log", buf, n);
        s_ramWaits = true;
        return;
    }
#endif
    if (h == INVALID_HANDLE_VALUE)
        return;
    SetFilePointer(h, 0, NULL, FILE_END);
#ifdef UNDER_CE
    if (s_ramWaits)   // the lines kept in RAM meanwhile, before this one
        RamLogFlush(L"\\Temp\\VestaHome.log", L"\\Temp\\VestaHome.old.log", h);
    s_ramWaits = false;
#endif
    DWORD w;
    WriteFile(h, buf, n, &w, NULL);
    CloseHandle(h);
}

void VLog(const wchar_t* fmt, ...)
{
    if (!s_ready || !LogsOnNow())
        return;
    char buf[1400];
    va_list a;
    va_start(a, fmt);
    int n = LogLine(buf, sizeof(buf), fmt, a);
    va_end(a);
    if (!n)
        return;
    EnterCriticalSection(&s_logLock);
    LogWrite(buf, n);
    LeaveCriticalSection(&s_logLock);
}
