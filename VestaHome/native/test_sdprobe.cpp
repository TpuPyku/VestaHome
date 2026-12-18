// test_sdprobe.cpp - sdprobe.h on the PC's disk: a folder that takes the file, one that doesn't exist, a probe file
// that can't be written over (read-only - as the card gone read-only)
#include <stdio.h>
#include <string.h>
#include "sdprobe.h"

static int s_fail, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_fail++;
        printf("FAIL: %s\n", what);
    }
}

// The fake card: writes or reads only `s_short` bytes less, or fails, or gives back a byte changed.
static int s_mode;   // 0 the real file, 1 a write fails, 2 a write short, 3 a read fails, 4 a read short, 5 a read changed

static BOOL FakeWrite(HANDLE f, const void* p, DWORD n, DWORD* done)
{
    if (s_mode == 1)
        return FALSE;
    BOOL ok = WriteFile(f, p, s_mode == 2 ? n - 1 : n, done, NULL);
    return ok;
}

static BOOL FakeRead(HANDLE f, void* p, DWORD n, DWORD* done)
{
    if (s_mode == 3)
        return FALSE;
    BOOL ok = ReadFile(f, p, n, done, NULL);
    if (s_mode == 4)
        *done = n - 1;
    if (s_mode == 5)
        ((char*)p)[n - 1] ^= 1;
    return ok;
}

int main()
{
    wchar_t dir[MAX_PATH], file[MAX_PATH];
    GetCurrentDirectory(MAX_PATH, dir);
    wcscat(dir, L"\\obj\\sdprobe\\");
    CreateDirectory(dir, NULL);
    _snwprintf(file, MAX_PATH, L"%s%s", dir, kSdProbeName);
    SetFileAttributes(file, FILE_ATTRIBUTE_NORMAL);
    DeleteFile(file);

    DWORD err = 0;
    Check(SdProbe(dir, 12345, &err) == SD_OK, "a writable folder: passes");
    Check(GetFileAttributes(file) == 0xFFFFFFFF, "the probe removed after");
    Check(SdProbe(dir, 0, &err) == SD_OK, "again, another stamp: passes");
    Check(SdProbe(L"Z:\\no\\such\\folder\\", 1, &err) == SD_WRITE, "no such folder: the write fails");
    Check(err != 0, "no such folder: the error told");

    HANDLE h = CreateFile(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    CloseHandle(h);
    SetFileAttributes(file, FILE_ATTRIBUTE_READONLY);
    err = 0;
    Check(SdProbe(dir, 7, &err) == SD_WRITE, "can't write over the probe (read-only): the write fails");
    Check(err == ERROR_ACCESS_DENIED, "read-only: access denied told (not the delete's error after)");
    SetFileAttributes(file, FILE_ATTRIBUTE_NORMAL);
    DeleteFile(file);

    static const SdIo fake = { FakeWrite, FakeRead };
    static const int step[6] = { SD_OK, SD_WRITE, SD_WRITE, SD_READ, SD_READ, SD_DIFFER };
    static const char* what[6] = { "the fake card, all well: passes", "a write fails: the write step",
                                   "a write short: the write step", "a read fails: the read step",
                                   "a read short: the read step", "a byte read back changed: differs" };
    for (s_mode = 0; s_mode < 6; s_mode++) {
        Check(SdProbeWith(dir, 99, &fake, &err) == step[s_mode], what[s_mode]);
        Check(GetFileAttributes(file) == 0xFFFFFFFF, "the probe removed after, whatever happened");
    }

    // The verdict: red only after two failures in a row; after a failure again in a minute, all well - in 10.
    int fails = 0;
    bool bad = true;
    Check(SdProbeNext(true, &fails, &bad) == 600000 && !bad && fails == 0, "passes: well, next in 10 min");
    Check(SdProbeNext(false, &fails, &bad) == 60000 && !bad && fails == 1, "one failure: not red yet, again in 1 min");
    Check(SdProbeNext(false, &fails, &bad) == 60000 && bad && fails == 2, "two in a row: red, again in 1 min");
    Check(SdProbeNext(false, &fails, &bad) == 60000 && bad && fails == 3, "three: still red");
    Check(SdProbeNext(true, &fails, &bad) == 600000 && !bad && fails == 0, "passes again: well, the count reset");
    Check(SdProbeNext(false, &fails, &bad) == 60000 && !bad, "a failure after a pass: not red");

    printf("%d checks, %d failed\n", s_checks, s_fail);
    return s_fail;
}
