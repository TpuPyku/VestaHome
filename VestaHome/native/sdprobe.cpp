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

bool SdProbeWith(const wchar_t* dir, DWORD stamp, const SdIo* io)
{
    wchar_t path[MAX_PATH];
    _snwprintf(path, MAX_PATH, L"%s%s", dir, kSdProbeName);
    path[MAX_PATH - 1] = 0;
    DWORD put[4] = { stamp, ~stamp, stamp ^ 0x5A5AA5A5, GetTickCount() }, got[4] = { 0, 0, 0, 0 };
    bool ok = Whole(path, true, put, sizeof(put), io) && Whole(path, false, got, sizeof(got), io) &&
              !memcmp(put, got, sizeof(put));
    return DeleteFile(path) && ok;
}

bool SdProbe(const wchar_t* dir, DWORD stamp)
{
    static const SdIo io = { FileWrite, FileRead };
    return SdProbeWith(dir, stamp, &io);
}
