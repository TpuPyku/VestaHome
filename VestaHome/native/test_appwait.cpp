// test_appwait.cpp - which window of a program started from «Программы» comes to the front and when the wait for it
// ends (appwait.h), on the PC.
#include <windows.h>
#include <stdio.h>
#include "appwait.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void Steps()
{
    // AppWaitStep(left, own, fresh, exited, elapsed)
    Check(AppWaitStep(false, false, false, false, 0) == AW_WAIT, "nothing yet: wait");
    Check(AppWaitStep(false, true, false, false, 300) == AW_RAISE, "its own window: raised");
    Check(AppWaitStep(false, true, true, true, 300) == AW_RAISE, "its own window before a new one");
    Check(AppWaitStep(true, true, false, false, 300) == AW_LEFT, "another screen opened: its window left alone");
    Check(AppWaitStep(true, false, true, true, 300) == AW_LEFT, "another screen opened: a new window left alone");
    Check(AppWaitStep(false, false, true, true, 300) == AW_RAISE_NEW, "the launcher ended, a new window: raised");
    Check(AppWaitStep(false, false, true, false, 300) == AW_WAIT, "a new window, its own may still come: wait");
    Check(AppWaitStep(false, false, false, true, 300) == AW_WAIT, "the launcher ended, nothing new yet: wait");
    Check(AppWaitStep(false, false, true, false, kAppWaitMs - 1) == AW_WAIT, "1 ms before the end: still wait");
    Check(AppWaitStep(false, false, true, false, kAppWaitMs) == AW_RAISE_NEW, "the wait over: the new window");
    Check(AppWaitStep(false, false, false, false, kAppWaitMs) == AW_TIMEOUT, "the wait over, nothing: given up");
    Check(AppWaitStep(false, false, false, true, kAppWaitMs) == AW_TIMEOUT, "the launcher ended, nothing: given up");
    Check(AppWaitStep(false, true, false, false, kAppWaitMs + 5) == AW_RAISE, "its own window at the last tick");
    Check(kAppWaitMs == 60000, "a minute in all (slow card, big maps)");
}

static void Snap()
{
    AppSnap s;
    AppSnapClear(&s);
    Check(s.n == 0 && !s.full, "cleared: empty");
    s.pid[0] = 7;   // (what lies past n is not in it)
    Check(AppWinNew(&s, 7, 1, L"navitel"), "empty: every process new");
    AppSnapAdd(&s, 7);
    Check(s.n == 1 && s.pid[0] == 7, "empty: the first one added");
    s.pid[1] = 9;
    AppSnapAdd(&s, 9);
    Check(s.n == 2 && s.pid[1] == 9, "past n: added");
    AppSnapAdd(&s, 7);
    Check(s.n == 2, "a process with two windows counted once");
    Check(!AppWinNew(&s, 7, 1, L"navitel"), "a process with a window at the start: not new");
    Check(!AppWinNew(&s, 9, 1, L"navitel"), "the second one too");
    Check(AppWinNew(&s, 8, 1, L"navitel"), "a process without a window at the start: new");
    Check(!AppWinNew(&s, 1, 1, L"VestaHome"), "VestaHome's own: never");
    Check(!AppWinNew(&s, 8, 1, L"HHTaskBar"), "the shell's taskbar: never");
    Check(!AppWinNew(&s, 8, 1, L"MS_SIPBUTTON"), "the input panel's button: never");
    Check(!AppWinNew(&s, 8, 1, L"SipWndClass"), "the input panel: never");
    Check(AppWinNew(&s, 8, 1, L"Dialog"), "a dialog of a new process: new");
    AppSnap f;
    AppSnapClear(&f);
    for (unsigned long p = 100; p < 100 + kAppSnapMax; p++)
        AppSnapAdd(&f, p);
    Check(!f.full && f.n == kAppSnapMax, "as many as it holds: not full");
    Check(AppWinNew(&f, 5, 1, L"navitel"), "not full: a new one is new");
    AppSnapAdd(&f, 99);
    Check(f.full && f.n == kAppSnapMax, "one more: full");
    Check(!AppWinNew(&f, 5, 1, L"navitel"), "full: nothing is known to be new");
    AppSnapAdd(&f, 100);
    Check(f.full && f.n == kAppSnapMax, "full, one it has: still full");
}

static void ExeName()
{
    Check(AppExeIs(L"\\SDMemory\\Navitel\\Navitel.exe", L"navitel.exe"), "its exe, the case aside");
    Check(AppExeIs(L"Navitel.exe", L"Navitel.exe"), "a path without a folder");
    Check(!AppExeIs(L"\\SDMemory\\Navitel\\Navitel.exe", L"Navitel.ex"), "a shorter name: not it");
    Check(!AppExeIs(L"\\SDMemory\\Navitel\\MortScript.exe", L"Navitel.exe"), "another exe: not it");
    Check(!AppExeIs(L"\\SDMemory\\Navitel\\", L""), "no exe in the path: nothing matches");
    Check(!AppExeIs(L"", L""), "empty: nothing matches");
    Check(AppExeIs(L"\\d\\x", L"X"), "a one-letter exe");
}

int main()
{
    Steps();
    Snap();
    ExeName();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
