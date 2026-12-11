// test_vhlog.cpp - vhlog.cpp on the PC: the switch's flag, the lines, the rotation (test_vhlog.bat). The folder: obj\vhlog_t\
// (the PC's flag and log are in the exe's folder given to VLogInit).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "vlogfile.h"
#include "vhlog.h"

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static wchar_t s_dir[MAX_PATH], s_flag[MAX_PATH], s_log[MAX_PATH];

static bool Exists(const wchar_t* p)
{
    return GetFileAttributes(p) != 0xFFFFFFFF;
}

static DWORD Size(const wchar_t* p)
{
    WIN32_FILE_ATTRIBUTE_DATA a;
    return GetFileAttributesEx(p, GetFileExInfoStandard, &a) ? a.nFileSizeLow : 0;
}

// The log's text (UTF-8) into buf; its length
static int ReadLog(char* buf, int room)
{
    HANDLE h = CreateFile(s_log, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD n = 0;
    if (h != INVALID_HANDLE_VALUE) {
        ReadFile(h, buf, room - 1, &n, NULL);
        CloseHandle(h);
    }
    buf[n] = 0;
    return (int)n;
}

static bool LastLineEnds(const char* tail)   // the log's last line ends with tail + CR LF
{
    static char buf[4096];
    int n = ReadLog(buf, sizeof(buf));
    int t = (int)strlen(tail);
    return n >= t + 2 && !memcmp(buf + n - t - 2, tail, t) && !memcmp(buf + n - 2, "\r\n", 2);
}

static void Clean()
{
    WIN32_FIND_DATA fd;
    wchar_t mask[MAX_PATH], p[MAX_PATH];
    _snwprintf(mask, MAX_PATH, L"%s*", s_dir);
    HANDLE ff = FindFirstFile(mask, &fd);
    if (ff == INVALID_HANDLE_VALUE)
        return;
    do {
        _snwprintf(p, MAX_PATH, L"%s%s", s_dir, fd.cFileName);
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            DeleteFile(p);
    } while (FindNextFile(ff, &fd));
    FindClose(ff);
}

int main()
{
    GetModuleFileName(NULL, s_dir, MAX_PATH);
    wcscpy(wcsrchr(s_dir, L'\\') + 1, L"vhlog_t\\");
    CreateDirectory(s_dir, NULL);
    Clean();
    _snwprintf(s_flag, MAX_PATH, L"%sVestaLogs.on", s_dir);

    VLog(L"before the start");   // (no folder yet, no lock: nothing, no fall)
    Check(!VLogsOn(), "before VLogInit: off");

    VLogInit(s_dir);
    Check(!VLogsOn(), "no flag: off");
    Check(VLogPath(s_dir, L"VestaHome", s_log), "the log's path");
    VLog(L"off %d", 1);
    Check(!Exists(s_log), "off: no line, no file");

    VLogsSet(true);
    Check(VLogsOn(), "switched on: on");
    Check(Exists(s_flag) && Size(s_flag) == 1, "switched on: the flag written (one byte)");
    Check(LastLineEnds("\xd0\xb6\xd1\x83\xd1\x80\xd0\xbd\xd0\xb0\xd0\xbb\xd1\x8b \xd0\xb2\xd0\xba\xd0\xbb\xd1\x8e"
                       "\xd1\x87\xd0\xb5\xd0\xbd\xd1\x8b"), "switched on: its line (UTF-8)");
    VLog(L"x %d %s", 5, L"y");
    Check(LastLineEnds("x 5 y"), "a line: formatted, CR LF");
    {
        char buf[4096];
        ReadLog(buf, sizeof(buf));
        char* last = buf + strlen(buf) - 2;
        while (last > buf && last[-1] != '\n')
            last--;
        unsigned up, hh, mm, ss;
        Check(sscanf(last, "%6u %2u:%2u:%2u x 5 y", &up, &hh, &mm, &ss) == 4 && last[6] == ' ' && last[9] == ':',
              "a line: uptime (6 wide) and the clock first");
    }

    // past 1 MB: into <its name>.old.log, a new one begun
    wchar_t old[MAX_PATH];
    wcscpy(old, s_log);
    wcscpy(old + wcslen(old) - 4, L".old.log");
    {
        HANDLE h = CreateFile(s_log, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, 0, NULL);
        SetFilePointer(h, 1024 * 1024, NULL, FILE_BEGIN);
        SetEndOfFile(h);
        CloseHandle(h);
    }
    VLog(L"at 1 MB");
    Check(Exists(s_log) && Size(s_log) > 1024 * 1024 && !Exists(old), "at 1 MB exactly: not turned yet");
    VLog(L"past 1 MB");
    Check(Exists(old) && Size(old) > 1024 * 1024, "past 1 MB: the old one is <name>.old.log");
    Check(Size(s_log) < 100 && LastLineEnds("past 1 MB"), "past 1 MB: the line begins a new one");

    VLogsSet(false);
    Check(!VLogsOn(), "switched off: off");
    Check(!Exists(s_flag), "switched off: the flag deleted");
    Check(LastLineEnds("\xd0\xb6\xd1\x83\xd1\x80\xd0\xbd\xd0\xb0\xd0\xbb\xd1\x8b \xd0\xb2\xd1\x8b\xd0\xba\xd0\xbb\xd1\x8e"
                       "\xd1\x87\xd0\xb5\xd0\xbd\xd1\x8b"), "switched off: its line, the last one");
    DWORD was = Size(s_log);
    VLog(L"off again");
    Check(Size(s_log) == was, "off: no more lines");

    Check(FlagWrite(s_flag) && Size(s_flag) == 1, "FlagWrite: one byte");
    VLogInit(s_dir);
    Check(VLogsOn(), "the flag there at the start: on");
    wchar_t bad[MAX_PATH];
    _snwprintf(bad, MAX_PATH, L"%snone\\x.on", s_dir);
    Check(!FlagWrite(bad), "FlagWrite: no folder - false");

    Clean();
    printf("test_vhlog: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
