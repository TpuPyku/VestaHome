// sdprobe.h - is a memory card still writable (the user 2026-12-17: cards in a microSD -> SD adapter go read-only on
// the move, and the logs stop being written without a word; vhcan21 17.12: "на карту нельзя писать", error 5).
// A small hidden file written, read back and removed.
#pragma once
#include <windows.h>

// The probe's file name in the card's root.
extern const wchar_t* const kSdProbeName;

// What a probe ends with: passed, or the step that failed (the log tells it with the error).
enum { SD_OK, SD_WRITE, SD_READ, SD_DIFFER, SD_DELETE };

// dir: the card's root ending with '\'; stamp: what to write (a different one each time, so a stale file can't pass).
// SD_OK: written, read back the same, removed; otherwise the failed step, *err its GetLastError().
int SdProbe(const wchar_t* dir, DWORD stamp, DWORD* err);

// The same with the file's write and read given (the tests: a card that takes or gives back fewer bytes, or other ones).
struct SdIo {
    BOOL (*write)(HANDLE f, const void* p, DWORD n, DWORD* done);
    BOOL (*read)(HANDLE f, void* p, DWORD n, DWORD* done);
};
int SdProbeWith(const wchar_t* dir, DWORD stamp, const SdIo* io, DWORD* err);

// After a probe: whether the card counts as bad and the wait before the next one, ms (sheet 49, the user 2026-12-18:
// the mark red for a couple of minutes after the unit's start while the card writes). One failure is not enough, two
// in a row are; after a failure again in a minute, all well - in 10 minutes. *fails: failures in a row (0 at first).
DWORD SdProbeNext(bool ok, int* fails, bool* bad);
