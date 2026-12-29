// updcard.cpp - VestaHome updated from a card (updcard.h).
#include "updcard.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vupdate.h"   // VestaCore: the installer's version and signature, the job, the set
#include "updarm.h"
#include "instwait.h"
#include "stubcan.h"

// A small file whole, 0-ended (cap with the 0); its length, -1 none.
static int FileRead(const wchar_t* path, char* t, int cap)
{
    DWORD got = 0;
    HANDLE f = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return -1;
    ReadFile(f, t, cap - 1, &got, NULL);
    CloseHandle(f);
    t[got] = 0;
    return (int)got;
}

// A small file written through to the disk (the MCU's reset is a power cut: the cache would never reach \SDMMC)
static bool FileWrite(const wchar_t* path, const char* t, int n)
{
    HANDLE f = n > 0 ? CreateFile(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_WRITE_THROUGH, NULL)
                     : INVALID_HANDLE_VALUE;
    DWORD w = 0;
    bool ok = f != INVALID_HANDLE_VALUE && WriteFile(f, t, n, &w, NULL) && (int)w == n && FlushFileBuffers(f);
    if (f != INVALID_HANDLE_VALUE)
        CloseHandle(f);
    return ok;
}

// The set in dir still to install: its version to set, installed already - to done ("" - none).
static void SetLook(const wchar_t* dir, char* set, char* done)
{
    wchar_t p[MAX_PATH];
    static char bt[4096], rt[4096];   // (bundle.txt's version line is at its top; one thread looks)
    _snwprintf(p, MAX_PATH, L"%sbundle.txt", dir);
    int n = FileRead(p, bt, sizeof(bt));
    _snwprintf(p, MAX_PATH, L"%sresult.txt", dir);
    int m = FileRead(p, rt, sizeof(rt));
    if (n >= 0 && UpdateSetPending(bt, n, m < 0 ? NULL : rt, m, set, 32))
        return;
    strcpy(done, set);   // (the version is told of an installed one too)
    set[0] = 0;
}

void UpdLook(const wchar_t* const* dirs, int n, UpdState* u)
{
    memset(u, 0, sizeof(*u));
    u->result = -1;
    for (int i = 0; i < n && u->result < 0; i++) {
        wchar_t sig[MAX_PATH];
        if (i == 0) {   // the set's folder: only while its set is still to install
            SetLook(dirs[0], u->set, u->done);
            if (!u->set[0])
                continue;
        } else {
            u->set[0] = 0;
        }
        _snwprintf(u->exe, MAX_PATH, L"%sVestaHomeInstall.exe", dirs[i]);
        _snwprintf(sig, MAX_PATH, L"%sVestaHomeInstall.sig", dirs[i]);
        if (GetFileAttributes(u->exe) != 0xFFFFFFFF)
            u->result = UpdateCheck(u->exe, sig, NULL, 0, u->ver, 32, u->sha);
    }
    u->state = 2;
}

static UpdState              s_new;    // the thread's, taken by the window (UpdLookTake)
static volatile LONG         s_busy;
static const wchar_t* const* s_dirs;
static int                   s_dirN;
static HWND                  s_wnd;
static UINT                  s_msg;

static DWORD WINAPI LookThread(LPVOID)
{
    UpdLook(s_dirs, s_dirN, &s_new);
    PostMessage(s_wnd, s_msg, 0, 0);
    return 0;
}

bool UpdLookStart(const wchar_t* const* dirs, int n, HWND wnd, UINT msg)
{
    if (InterlockedExchange((LONG*)&s_busy, 1))
        return false;
    s_dirs = dirs;
    s_dirN = n;
    s_wnd = wnd;
    s_msg = msg;
    HANDLE t = CreateThread(NULL, 0, LookThread, NULL, 0, NULL);
    if (t)
        CloseHandle(t);
    else
        s_busy = 0;
    return true;
}

void UpdLookTake(UpdState* u)
{
    *u = s_new;
    s_busy = 0;
}

int UpdCardWhat(const UpdState* u, const char* mine)
{
    if (u->state != 2 || u->result != UPDATE_OK)
        return UPDGO_NONE;
    return UpdGoWhat(UpdateVersionCmp(u->ver, mine), u->set[0] != 0,
                     UpdateVersionCmp(u->ver, UPD_SET_ONLY_FROM) >= 0);
}

// The loader on the unit knows the boot job (stubcan.h): its file read whole (it is ~100 KB)
bool UpdStubCan(const wchar_t* loader)
{
    HANDLE f = CreateFile(loader, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return false;
    DWORD n = GetFileSize(f, NULL), got = 0;
    unsigned char* b = n && n < (4u << 20) ? (unsigned char*)malloc(n) : NULL;
    bool can = b && ReadFile(f, b, n, &got, NULL) && StubKnowsUpdate(b, (int)got);
    free(b);
    CloseHandle(f);
    return can;
}

int UpdArmAsk(const wchar_t* exe, bool* started, bool* finished, DWORD* code)
{
    wchar_t cmd[16] = L"vh-arm";
    PROCESS_INFORMATION pi;
    HANDLE step = InstStepEvent();
    *started = CreateProcess(exe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, NULL, &pi) != 0;
    *finished = false;
    *code = 2;
    if (*started) {
        *finished = InstWait(pi.hProcess, step, 90000);   // (the set checked: as long as it goes on)
        GetExitCodeProcess(pi.hProcess, code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    if (step)
        CloseHandle(step);
    return UpdArmWhat(*started, *finished, *code);
}

bool UpdJobPut(const UpdState* u, int go, const wchar_t* job, const wchar_t* setOnly)
{
    char t[700];
    int n = UpdateJobText(u->exe, u->ver, u->sha, t, sizeof(t));
    // On the disk at once (the testers 2026-11-28: "Обновить" restarted, nothing installed - the MCU's reset is a power
    // cut: the job left in the file system's cache never reached \SDMMC; the power button's off is one too). The set
    // alone marked first: the job never runs without its mark.
    bool ok = go == UPDGO_SET ? FileWrite(setOnly, u->set, (int)strlen(u->set)) : (DeleteFile(setOnly), true);
    ok = ok && FileWrite(job, t, n);
    if (!ok)
        DeleteFile(setOnly);
    return ok;
}

bool UpdSeen(const wchar_t* file, const char* set)
{
    char t[33];
    return set[0] && FileRead(file, t, sizeof(t)) > 0 && !strcmp(t, set);
}

void UpdSeenPut(const wchar_t* file, const char* set)
{
    FileWrite(file, set, (int)strlen(set));
}

// An outcome the installer left: r holds it, ver and why point into it (NULL none); false - no file.
static bool ResRead(const wchar_t* path, wchar_t* r, int cap, wchar_t** ver, wchar_t** why)
{
    int n = FileRead(path, (char*)r, (cap - 1) * 2);
    if (n < 0)
        return false;
    r[n / 2] = 0;
    *ver = wcschr(r, L'\n');
    *why = *ver ? wcschr(*ver + 1, L'\n') : NULL;
    if (*ver)
        *(*ver)++ = 0;
    if (*why)
        *(*why)++ = 0;
    return true;
}

bool UpdLastText(const wchar_t* res, wchar_t* out, int cap)
{
    static wchar_t r[600];
    wchar_t *ver, *why;
    if (!ResRead(res, r, 600, &ver, &why))
        return false;
    if (!wcscmp(r, L"ok"))
        _snwprintf(out, cap, L"Последнее обновление: установлена %s", ver ? ver : L"?");
    else
        _snwprintf(out, cap, L"Последнее обновление не удалось: %s", why ? why : L"?");
    out[cap - 1] = 0;
    return true;
}

bool UpdSetText(const wchar_t* res, wchar_t* out, int cap)
{
    static wchar_t r[2100];
    wchar_t *ver, *why;
    if (!ResRead(res, r, 2100, &ver, &why))
        return false;
    for (wchar_t* c = why; c && *c; c++)   // (its lines as one text: the screen wraps it)
        if (*c == L'\n')
            *c = L' ';
    _snwprintf(out, cap, L"%s%s", wcscmp(r, L"ok") ? L"Не всё установлено. " : L"", why ? why : L"?");
    out[cap - 1] = 0;
    return true;
}
