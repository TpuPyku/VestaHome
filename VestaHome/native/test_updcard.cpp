// test_updcard.cpp - updcard.cpp on the PC (test_updcard.bat): the cards looked at (made-up folders under
// obj\updcard_t\: no installer, one without its version, the set's folder with its set still to install or done),
// what "Обновить" puts, the boot job and the set's mark written, the outcomes' texts; the look in its thread.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "updcard.h"
#include "updarm.h"
#include "vupdate.h"

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static wchar_t s_root[MAX_PATH], s_set[MAX_PATH], s_a[MAX_PATH], s_b[MAX_PATH];
static const wchar_t* s_dirs[3] = { s_set, s_a, s_b };

static void Path(wchar_t* p, const wchar_t* dir, const wchar_t* name)
{
    _snwprintf(p, MAX_PATH, L"%s%s", dir, name);
    p[MAX_PATH - 1] = 0;
}

static void Put(const wchar_t* dir, const wchar_t* name, const void* data, int n)
{
    wchar_t p[MAX_PATH];
    Path(p, dir, name);
    HANDLE h = CreateFile(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD w;
    WriteFile(h, data, n, &w, NULL);
    CloseHandle(h);
}

static void Gone(const wchar_t* dir, const wchar_t* name)
{
    wchar_t p[MAX_PATH];
    Path(p, dir, name);
    DeleteFile(p);
}

static int Read(const wchar_t* dir, const wchar_t* name, char* buf, int cap)   // -1 none
{
    wchar_t p[MAX_PATH];
    Path(p, dir, name);
    HANDLE h = CreateFile(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return -1;
    DWORD n = 0;
    ReadFile(h, buf, cap - 1, &n, NULL);
    CloseHandle(h);
    buf[n] = 0;
    return (int)n;
}

static void TestLook()
{
    UpdState u;
    UpdLook(s_dirs, 3, &u);
    Check(u.state == 2 && u.result == -1 && !u.set[0] && !u.done[0], "no installer anywhere: -1, looked");
    Put(s_b, L"VestaHomeInstall.exe", "MZ no version", 13);
    UpdLook(s_dirs, 3, &u);
    Check(u.result == UPDATE_NO_MARK && !u.set[0] && wcsstr(u.exe, L"\\b\\VestaHomeInstall.exe"),
          "an installer without its version: NO_MARK, its place");
    Put(s_set, L"VestaHomeInstall.exe", "MZ", 2);
    UpdLook(s_dirs, 3, &u);
    Check(wcsstr(u.exe, L"\\b\\") && !u.set[0], "the set's folder without its bundle.txt: passed over");
    Put(s_set, L"bundle.txt", "version=1.4.1\n", 14);
    UpdLook(s_dirs, 3, &u);
    Check(wcsstr(u.exe, L"\\set\\") && !strcmp(u.set, "1.4.1") && !u.done[0] && u.result == UPDATE_NO_MARK,
          "a set still to install: its installer first, the set's version");
    Put(s_set, L"result.txt", "version=1.4.1\n", 14);
    UpdLook(s_dirs, 3, &u);
    Check(wcsstr(u.exe, L"\\b\\") && !u.set[0], "the set installed (result.txt): the plain installer");
    Gone(s_b, L"VestaHomeInstall.exe");
    UpdLook(s_dirs, 3, &u);
    Check(u.result == -1 && !u.set[0] && !strcmp(u.done, "1.4.1"), "the set installed, no plain installer: told as installed");
    Put(s_b, L"VestaHomeInstall.exe", "MZ no version", 13);
    Put(s_a, L"VestaHomeInstall.exe", "MZ", 2);
    UpdLook(s_dirs, 3, &u);
    Check(wcsstr(u.exe, L"\\a\\") != NULL, "the first folder's installer wins");
}

static void TestWhat()
{
    UpdState u;
    memset(&u, 0, sizeof(u));
    u.state = 2;
    u.result = UPDATE_OK;
    strcpy(u.ver, "1.3.261212.1");
    Check(UpdCardWhat(&u, "1.3.261211.15") == UPDGO_ALL, "newer: all");
    Check(UpdCardWhat(&u, "1.3.261212.1") == UPDGO_NONE, "the same, no set: nothing");
    strcpy(u.set, "1.4");
    Check(UpdCardWhat(&u, "1.3.261213.1") == UPDGO_NONE, "older with a set, an installer putting old programs: nothing");
    strcpy(u.ver, UPD_SET_ONLY_FROM);
    Check(UpdCardWhat(&u, "2.0.261230") == UPDGO_SET, "older with a set (an installer that leaves the newer): the set");
    strcpy(u.ver, "1.3.261201.1");
    Check(UpdCardWhat(&u, "1.3.261213.1") == UPDGO_NONE, "older with a set, an installer before the set alone: nothing");
    Check(UpdCardWhat(&u, "1.3.261201.1") == UPDGO_ALL, "the same with a set: all");
    u.result = UPDATE_BAD_SIG;
    Check(UpdCardWhat(&u, "1.0") == UPDGO_NONE, "not signed: nothing");
    u.result = UPDATE_OK;
    u.state = 1;
    Check(UpdCardWhat(&u, "1.0") == UPDGO_NONE, "still looking: nothing");
}

static void TestJob()
{
    UpdState u;
    memset(&u, 0, sizeof(u));
    wcscpy(u.exe, L"\\SDMemory\\VestaHomeInstall\\VestaHomeInstall.exe");
    strcpy(u.ver, "1.3.2");
    strcpy(u.set, "1.4");
    wchar_t job[MAX_PATH], only[MAX_PATH], bad[MAX_PATH];
    Path(job, s_root, L"VestaUpdate.job");
    Path(only, s_root, L"VestaBundle.only");
    Path(bad, s_root, L"no folder\\VestaUpdate.job");
    char t[800];
    Put(s_root, L"VestaBundle.only", "old", 3);
    Check(UpdJobPut(&u, UPDGO_ALL, job, only), "all: written");
    Check(Read(s_root, L"VestaUpdate.job", t, sizeof(t)) > 0 && strstr(t, "version=1.3.2\n")
          && strstr(t, "VestaHomeInstall.exe\n"), "the job: the installer, its version");
    Check(Read(s_root, L"VestaBundle.only", t, sizeof(t)) < 0, "all: no set's mark");
    Check(UpdJobPut(&u, UPDGO_SET, job, only) && Read(s_root, L"VestaBundle.only", t, sizeof(t)) == 3
          && !strcmp(t, "1.4"), "the set alone: its mark, the set's version");
    Check(!UpdJobPut(&u, UPDGO_SET, bad, only) && Read(s_root, L"VestaBundle.only", t, sizeof(t)) < 0,
          "the job not written: the mark taken back");
    u.set[0] = 0;
    Check(!UpdJobPut(&u, UPDGO_SET, job, only), "the set alone without its version: not written");
}

static void Res(const wchar_t* name, const wchar_t* text)
{
    Put(s_root, name, text, (int)wcslen(text) * 2);
}

static void TestTexts()
{
    wchar_t res[MAX_PATH], out[200];
    Path(res, s_root, L"VestaUpdate.res");
    DeleteFile(res);
    Check(!UpdLastText(res, out, 200), "no outcome: false");
    Res(L"VestaUpdate.res", L"ok\n1.3.5\nall done");
    Check(UpdLastText(res, out, 200) && !wcscmp(out, L"Последнее обновление: установлена 1.3.5"), "ok: the version");
    Res(L"VestaUpdate.res", L"fail\n1.3.5\nno room");
    Check(UpdLastText(res, out, 200) && !wcscmp(out, L"Последнее обновление не удалось: no room"), "fail: why");
    Res(L"VestaUpdate.res", L"fail");
    Check(UpdLastText(res, out, 200) && !wcscmp(out, L"Последнее обновление не удалось: ?"), "fail without why: ?");
    Res(L"VestaUpdate.res", L"ok");
    Check(UpdLastText(res, out, 200) && !wcscmp(out, L"Последнее обновление: установлена ?"), "ok without version: ?");
    UpdLastText(res, out, 10);
    Check(wcslen(out) == 9, "cut to its room, ended");
    Res(L"VestaBundle.res", L"ok\n1.4\nOSMapsCE\nVestaTrip");
    Path(res, s_root, L"VestaBundle.res");
    Check(UpdSetText(res, out, 200) && !wcscmp(out, L"OSMapsCE VestaTrip"), "the set ok: its lines as one");
    Res(L"VestaBundle.res", L"fail\n1.4\nVestaTrip: no room");
    Check(UpdSetText(res, out, 200) && !wcscmp(out, L"Не всё установлено. VestaTrip: no room"), "the set failed");
    Res(L"VestaBundle.res", L"ok\n1.4");
    Check(UpdSetText(res, out, 200) && !wcscmp(out, L"?"), "nothing said: ?");
    DeleteFile(res);
    Check(!UpdSetText(res, out, 200), "no set's outcome: false");
    Path(res, s_root, L"VestaBundle.seen");
    Check(!UpdSeen(res, "261228-e7be"), "no set offered yet");
    UpdSeenPut(res, "261228-e7be");
    Check(UpdSeen(res, "261228-e7be") && !UpdSeen(res, "261229-e82f") && !UpdSeen(res, "261228-e7b"), "that set seen, no other");
    UpdSeenPut(res, "261229-e82f");
    Check(UpdSeen(res, "261229-e82f") && !UpdSeen(res, "261228-e7be"), "the last one kept");
    Check(!UpdSeen(res, ""), "no set: not seen");
    DeleteFile(res);
}

static void TestThread()
{
    HWND w = CreateWindow(L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
    UpdState u;
    memset(&u, 0, sizeof(u));
    Check(UpdLookStart(s_dirs, 3, w, WM_APP + 35), "a look started");
    MSG m;
    bool got = false;
    DWORD t0 = GetTickCount();
    while (!got && GetTickCount() - t0 < 5000)
        if (PeekMessage(&m, w, WM_APP + 35, WM_APP + 35, PM_REMOVE))
            got = true;
        else
            Sleep(10);
    Check(got, "its result posted");
    UpdLookTake(&u);
    Check(u.state == 2 && wcsstr(u.exe, L"\\a\\"), "taken: what it found");
    Check(UpdLookStart(s_dirs, 3, w, WM_APP + 35), "taken: another may start");
    t0 = GetTickCount();
    while (!PeekMessage(&m, w, WM_APP + 35, WM_APP + 35, PM_REMOVE) && GetTickCount() - t0 < 5000)
        Sleep(10);
    Check(!UpdLookStart(s_dirs, 3, w, WM_APP + 35), "not taken yet: no second look");
    UpdLookTake(&u);
    DestroyWindow(w);
}

static void TestStub()   // the loader's file: the job's name in UTF-16 in it
{
    wchar_t p[MAX_PATH];
    _snwprintf(p, MAX_PATH, L"%sG3NavHMI.exe", s_a);
    DeleteFile(p);
    Check(!UpdStubCan(p), "no loader: no");
    const char knows[] = "MZ..V\0e\0s\0t\0a\0U\0p\0d\0a\0t\0e\0.\0j\0o\0b\0..";
    Put(s_a, L"G3NavHMI.exe", knows, sizeof(knows) - 1);
    Check(UpdStubCan(p), "a loader with the job's name: it knows");
    Put(s_a, L"G3NavHMI.exe", "MZ..VestaUpdate.job..", 21);
    Check(!UpdStubCan(p), "the name not in UTF-16: an old one");
    Put(s_a, L"G3NavHMI.exe", "", 0);
    Check(!UpdStubCan(p), "an empty file: no");
    DeleteFile(p);
}

int main()
{
    GetCurrentDirectory(MAX_PATH, s_root);
    wcscat(s_root, L"\\obj\\updcard_t\\");
    CreateDirectory(s_root, NULL);
    Path(s_set, s_root, L"set\\");
    Path(s_a, s_root, L"a\\");
    Path(s_b, s_root, L"b\\");
    const wchar_t* names[] = { L"VestaHomeInstall.exe", L"bundle.txt", L"result.txt" };
    for (int d = 0; d < 3; d++) {
        CreateDirectory(s_dirs[d], NULL);
        for (int k = 0; k < 3; k++)
            Gone(s_dirs[d], names[k]);
    }
    TestLook();
    TestWhat();
    TestJob();
    TestTexts();
    TestThread();
    TestStub();
    printf("test_updcard: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
