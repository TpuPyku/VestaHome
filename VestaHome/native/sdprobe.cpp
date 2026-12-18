// sdprobe.cpp - see sdprobe.h
#include <stdio.h>
#include <string.h>
#include "sdprobe.h"

const wchar_t* const kSdProbeName = L"VestaHome.probe";

static BOOL FileWrite(HANDLE f, const void* p, DWORD n, DWORD* done)
{
    return WriteFile(f, p, n, done, NULL) && FlushFileBuffers(f);
}

static BOOL FileRead(HANDLE f, void* p, DWORD n, DWORD* done)
{
    return ReadFile(f, p, n, done, NULL);
}

// The file opened, then all of n bytes moved one way or the other; closed.
static bool Whole(const wchar_t* path, bool put, void* p, DWORD n, const SdIo* io)
{
    HANDLE f = put ? CreateFile(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_HIDDEN, NULL)
                   : CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return false;
    DWORD done = 0;
    bool ok = (put ? io->write(f, p, n, &done) : io->read(f, p, n, &done)) && done == n;
    CloseHandle(f);
    return ok;
}

int SdProbeWith(const wchar_t* dir, DWORD stamp, const SdIo* io, DWORD* err)
{
    wchar_t path[MAX_PATH];
    _snwprintf(path, MAX_PATH, L"%s%s", dir, kSdProbeName);
    path[MAX_PATH - 1] = 0;
    DWORD put[4] = { stamp, ~stamp, stamp ^ 0x5A5AA5A5, GetTickCount() }, got[4] = { 0, 0, 0, 0 };
    int step = !Whole(path, true, put, sizeof(put), io)    ? SD_WRITE
               : !Whole(path, false, got, sizeof(got), io) ? SD_READ
               : memcmp(put, got, sizeof(put))             ? SD_DIFFER
                                                           : SD_OK;
    *err = GetLastError();   // before the delete's own
    if (!DeleteFile(path) && step == SD_OK) {
        step = SD_DELETE;
        *err = GetLastError();
    }
    return step;
}

int SdProbe(const wchar_t* dir, DWORD stamp, DWORD* err)
{
    static const SdIo io = { FileWrite, FileRead };
    return SdProbeWith(dir, stamp, &io, err);
}

DWORD SdProbeNext(bool ok, int* fails, bool* bad)
{
    *fails = ok ? 0 : *fails + 1;
    *bad = *fails >= 2;
    return ok ? 10 * 60000 : 60000;
}
