// appwait.h - a program started from «Программы» (vh_apps.inc RunApp): which of its windows comes to the front and
// when the wait for it ends (OnWaitTimer, every 300 ms). A user's unit 2026-12-02: Navitel ran, VestaHome stayed in
// front - its window was not there in 20 s (a slow card, big maps), or the exe started was a launcher (a MortScript)
// that started Navitel and ended, so no window of its process ever came. Now: up to a minute; a window of a new
// process taken when the launcher has ended (or the minute is over); nothing raised once the user went elsewhere.
#ifndef APPWAIT_H
#define APPWAIT_H

#include <wchar.h>

enum { kAppWaitMs = 60000, kAppSnapMax = 96 };

// The processes with a visible top-level window at the start: a window of theirs is not the started program's.
// full: there were more than it holds - then no window is known to be new.
struct AppSnap { unsigned long pid[kAppSnapMax]; int n; bool full; };

static void AppSnapClear(AppSnap* s)
{
    s->n = 0;
    s->full = false;
}

static void AppSnapAdd(AppSnap* s, unsigned long pid)
{
    for (int i = 0; i < s->n; i++)
        if (s->pid[i] == pid)
            return;
    if (s->n < kAppSnapMax)
        s->pid[s->n++] = pid;
    else
        s->full = true;
}

// A visible top-level window that came after the start (pid: its process, self: VestaHome's, cls: its class): of a
// process that had no visible window then, not ours, not the shell's taskbar or the input panel. (A program running
// hidden that shows itself counts too: Navitel's second copy hands over to the first and ends.)
static bool AppWinNew(const AppSnap* s, unsigned long pid, unsigned long self, const wchar_t* cls)
{
    static const wchar_t* const sys[] = { L"HHTaskBar", L"MS_SIPBUTTON", L"SipWndClass", 0 };
    if (s->full || pid == self)
        return false;
    for (int i = 0; i < s->n; i++)
        if (s->pid[i] == pid)
            return false;
    for (int k = 0; sys[k]; k++)
        if (!wcscmp(cls, sys[k]))
            return false;
    return true;
}

// What the wait does at a tick. left: the user opened another screen meanwhile; own: a window of the started process
// (or the "class!title" of apps.txt); fresh: a new window (AppWinNew); exited: the started process has ended;
// elapsed: ms since the start.
enum { AW_WAIT, AW_RAISE, AW_RAISE_NEW, AW_LEFT, AW_TIMEOUT };

static int AppWaitStep(bool left, bool own, bool fresh, bool exited, unsigned elapsed)
{
    if (left)
        return AW_LEFT;
    if (own)
        return AW_RAISE;
    bool over = elapsed >= (unsigned)kAppWaitMs;
    if (fresh && (exited || over))
        return AW_RAISE_NEW;
    return over ? AW_TIMEOUT : AW_WAIT;
}

// The process name proc (toolhelp's: the exe's file name) is the program of path: a copy started not from here
// (before VestaHome's restart, or by its launcher) found by its exe.
static bool AppExeIs(const wchar_t* path, const wchar_t* proc)
{
    const wchar_t* name = wcsrchr(path, L'\\');
    name = name ? name + 1 : path;
    return name[0] && !_wcsicmp(name, proc);
}

#endif
