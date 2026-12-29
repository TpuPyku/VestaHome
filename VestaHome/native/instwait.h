// instwait.h - the installer waited for while it works (the user 2026-12-29: the set with DOOM, 76 MB, does not get
// done). A fixed time ended it in the middle on a slow card; now it tells each step - the event below, set at every
// block copied or checked and every line shown - and only a silence of quietMs counts as hung. An installer from before
// tells nothing: quietMs in all, as it was. (VestaStub: vh-silent; VestaHome: vh-arm; VestaHomeInstall: the steps.)
#pragma once
#include <windows.h>

inline HANDLE InstStepEvent() { return CreateEvent(NULL, FALSE, FALSE, L"VestaInstallStep"); }   // (made before its start)

inline bool InstWait(HANDLE process, HANDLE step, DWORD quietMs)   // false: silent for quietMs, still running
{
    HANDLE h[2] = { process, step };
    for (;;) {
        DWORD r = WaitForMultipleObjects(step ? 2 : 1, h, FALSE, quietMs);
        if (r != WAIT_OBJECT_0 + 1)
            return r == WAIT_OBJECT_0;
    }
}
