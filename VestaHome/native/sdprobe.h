// sdprobe.h - is a memory card still writable (the user 2026-12-17: cards in a microSD -> SD adapter go read-only on
// the move, and the logs stop being written without a word; vhcan21 17.12: "на карту нельзя писать", error 5).
// A small hidden file written, read back and removed.
#pragma once
#include <windows.h>

// The probe's file name in the card's root.
extern const wchar_t* const kSdProbeName;

// dir: the card's root ending with '\'; stamp: what to write (a different one each time, so a stale file can't pass).
// true: written, read back the same, removed.
bool SdProbe(const wchar_t* dir, DWORD stamp);

// The same with the file's write and read given (the tests: a card that takes or gives back fewer bytes, or other ones).
struct SdIo {
    BOOL (*write)(HANDLE f, const void* p, DWORD n, DWORD* done);
    BOOL (*read)(HANDLE f, void* p, DWORD n, DWORD* done);
};
bool SdProbeWith(const wchar_t* dir, DWORD stamp, const SdIo* io);
