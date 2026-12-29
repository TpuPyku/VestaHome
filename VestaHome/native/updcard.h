// updcard.h - VestaHome updated from a card (updcard.cpp; the screen, the status line and when to look: the shell's
// vh_update.inc): the installer looked for on the cards (its version, its signature - VestaCore vupdate.h; the set from
// the card still to install), what "Обновить" puts, the boot job's files written through to the disk, the outcomes the
// installer left. The files' places are the shell's (the unit's paths), given to each call.
#pragma once
#include <windows.h>

struct UpdState {
    int           state;    // 0 not looked, 1 looking, 2 looked
    int           result;   // UPDATE_*, -1 no installer on the cards
    char          ver[32];
    char          set[32];  // the set's version when its installer is the one found ("" - a plain installer)
    char          done[32]; // the card's set installed from it already, no installer to offer: its version ("" none)
    unsigned char sha[32];
    wchar_t       exe[MAX_PATH];
};

// The cards looked at in a thread: dirs[0] the set's folder (its installer only while its set is still to install),
// then the installers' folders; the result posted to wnd as msg (UpdLookTake). false: a look goes on already.
bool UpdLookStart(const wchar_t* const* dirs, int n, HWND wnd, UINT msg);
void UpdLookTake(UpdState* u);   // (msg) the look's result
void UpdLook(const wchar_t* const* dirs, int n, UpdState* u);   // the same, here and now

// What "Обновить" puts (updarm.h UPDGO_*): a signed installer of a VestaHome newer than mine, or of a set still to install
int UpdCardWhat(const UpdState* u, const char* mine);

bool UpdStubCan(const wchar_t* loader);   // the loader on the unit knows the boot job (stubcan.h)
// The installer asked "vh-arm" (updarm.h), waited for 90 s at most: what follows (UPDARM_*); code: its exit code
int  UpdArmAsk(const wchar_t* exe, bool* started, bool* finished, DWORD* code);

// The boot job written through to the disk: go UPDGO_SET - setOnly (the set's version) first, else setOnly deleted;
// then job. false: not written (setOnly deleted).
bool UpdJobPut(const UpdState* u, int go, const wchar_t* job, const wchar_t* setOnly);

// The set offered by itself last (its version in a small file on the unit): not opened for it again (UpdAutoOffer)
bool UpdSeen(const wchar_t* file, const char* set);
void UpdSeenPut(const wchar_t* file, const char* set);

// The outcomes the installer left (UTF-16 "ok|fail\n<version>\n<what>"), as the screen shows them; false - no file
bool UpdLastText(const wchar_t* res, wchar_t* out, int cap);   // the last update's
bool UpdSetText(const wchar_t* res, wchar_t* out, int cap);    // the set's (its lines as one)
