// test_instwait.cpp - the installer waited for (instwait.h) on the PC (test_instwait.bat): an event for its process.
#include <stdio.h>
#include "instwait.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

struct Work { HANDLE end, step; int steps, everyMs; bool ends; };

static DWORD WINAPI Worker(LPVOID p)
{
    Work* w = (Work*)p;
    for (int i = 0; i < w->steps; i++) {
        Sleep(w->everyMs);
        SetEvent(w->step);
    }
    if (w->ends)
        SetEvent(w->end);
    return 0;
}

static bool Run(int steps, int everyMs, bool ends, DWORD quietMs, DWORD* took)
{
    Work w = { CreateEvent(NULL, TRUE, FALSE, NULL), InstStepEvent(), steps, everyMs, ends };
    DWORD t = GetTickCount();
    HANDLE th = CreateThread(NULL, 0, Worker, &w, 0, NULL);
    bool done = InstWait(w.end, w.step, quietMs);
    *took = GetTickCount() - t;
    WaitForSingleObject(th, INFINITE);
    CloseHandle(th);
    CloseHandle(w.end);
    CloseHandle(w.step);
    return done;
}

int main()
{
    DWORD t;
    Check(Run(12, 100, true, 500, &t) && t >= 1000, "steps longer than the quiet time in all: waited to the end");
    Check(!Run(3, 100, false, 400, &t) && t >= 600 && t < 1500, "steps, then silence: hung, counted from the last one");
    Check(!Run(0, 0, false, 200, &t) && t >= 180, "no steps told (an older installer): the time in all");
    HANDLE e = CreateEvent(NULL, TRUE, TRUE, NULL);
    Check(InstWait(e, NULL, 100), "no event: its end alone");
    ResetEvent(e);
    Check(!InstWait(e, NULL, 100), "no event, not ended: the time");
    HANDLE a = InstStepEvent(), b = InstStepEvent();
    SetEvent(a);
    Check(WaitForSingleObject(b, 0) == WAIT_OBJECT_0, "one event for both programs");
    printf("test_instwait: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
