// test_com3.cpp - com3.cpp on the PC (test_com3.bat): COM3 is a recording played back (com3_replay.bin in the made-up
// exe folder obj\com3_t\), the recording's file, its end told to the window, "stop", a file that cannot be made, the
// panel that does not end, the bridge alone.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "com3.h"
#include "canrec.h"

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

enum { kMsg = WM_APP + 40 };
static wchar_t s_dir[MAX_PATH], s_rec[MAX_PATH];
static HWND s_w;

static void Chunk(unsigned char* b, int* n, DWORD ms, const char* data, int len = -1)   // [ms u32][len u16][bytes]
{
    len = len < 0 ? (int)strlen(data) : len;
    unsigned char* p = b + *n;
    p[0] = (unsigned char)ms;
    p[1] = (unsigned char)(ms >> 8);
    p[2] = (unsigned char)(ms >> 16);
    p[3] = (unsigned char)(ms >> 24);
    p[4] = (unsigned char)len;
    p[5] = (unsigned char)(len >> 8);
    memcpy(p + 6, data, len);
    *n += 6 + len;
}

static void Replay(DWORD secondAt)   // "hello" at once, "abc" at secondAt
{
    unsigned char b[64];
    int n = 0;
    Chunk(b, &n, 0, "hello");
    Chunk(b, &n, secondAt, "abc");
    wchar_t p[MAX_PATH];
    _snwprintf(p, MAX_PATH, L"%scom3_replay.bin", s_dir);
    HANDLE h = CreateFile(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD w;
    WriteFile(h, b, n, &w, NULL);
    CloseHandle(h);
}

// A CAN module's frame (vcan3.h): 00 00 00 00 | type | code | data[8] | sum[2]
static void Frame(unsigned char* f, int type, int code, const unsigned char* d)
{
    memset(f, 0, 16);
    f[4] = (unsigned char)type;
    f[5] = (unsigned char)code;
    memcpy(f + 6, d, 8);
    unsigned s = 0;
    for (int i = 0; i < 14; i++)
        s += f[i];
    s = (0x10000 - s) & 0xFFFF;
    f[14] = (unsigned char)(s >> 8);
    f[15] = (unsigned char)s;
}

static void ReplayFrames()   // the wheel, the car's speed, a position
{
    unsigned char b[128], f[48];
    const unsigned char wheel[8] = { 0x80, 0x05 }, car[8] = { 0x04, 0xD2 }, pos[8] = { 2, 0, 0, 1, 0, 0, 0, 2 };
    Frame(f, 0, 0xc6, wheel);
    Frame(f + 16, 5, 0xd7, car);
    Frame(f + 32, 4, 0xa2, pos);
    int n = 0;
    Chunk(b, &n, 0, (const char*)f, 48);
    wchar_t p[MAX_PATH];
    _snwprintf(p, MAX_PATH, L"%scom3_replay.bin", s_dir);
    HANDLE h = CreateFile(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD w;
    WriteFile(h, b, n, &w, NULL);
    CloseHandle(h);
}

static bool Told(WPARAM* how, LPARAM* bytes)   // the end told to the window within 5 s
{
    MSG m;
    for (DWORD t0 = GetTickCount(); GetTickCount() - t0 < 5000; Sleep(10))
        if (PeekMessage(&m, s_w, kMsg, kMsg, PM_REMOVE)) {
            *how = m.wParam;
            *bytes = m.lParam;
            for (int i = 0; i < 50 && Com3Reads(); i++)   // (the thread ends right after)
                Sleep(10);
            return true;
        }
    return false;
}

static int FileBytes(const wchar_t* p, unsigned char* b, int cap)
{
    HANDLE h = CreateFile(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD n = 0;
    if (h == INVALID_HANDLE_VALUE)
        return -1;
    ReadFile(h, b, cap, &n, NULL);
    CloseHandle(h);
    return (int)n;
}

static void TestRecord()
{
    Replay(300);   // (over 255 ms: the time's second byte)
    DWORD e = 0;
    Check(Com3Record(s_rec, 0, false, &e) && Com3Recording() && Com3Reads(), "the recording started");
    Check(GetTickCount() - Com3RecStart() < 1000, "its start: now");
    WPARAM how = 9;
    LPARAM bytes = 0;
    Check(Told(&how, &bytes) && how == COM3_REC_DONE && bytes == 8, "the replay's end: recorded, 8 bytes");
    Check(!Com3Recording() && !Com3Reads() && Com3RecBytes() == 8, "it ended");
    unsigned char b[64];
    int n = FileBytes(s_rec, b, sizeof(b));
    Check(n == 20 && b[4] == 5 && !memcmp(b + 6, "hello", 5) && b[15] == 3 && !memcmp(b + 17, "abc", 3),
          "the file: the chunks as read, each with its time and length");
    DWORD at = b[11] | b[12] << 8;
    Check(at >= 300 && at < 1200, "the second chunk's time: when it came");
    VCan3 c;
    Com3Live(&c);
    Check(c.frames == 0, "no frames in the bytes: none decoded");
    char lines[64];
    Check(Com3GpsLines(lines, 64) == 0, "no GPS lines");
}

static void TestStop()
{
    Replay(10000);
    DWORD e = 0, t0 = GetTickCount();
    Com3Record(s_rec, 0, true, &e);
    Sleep(200);
    Com3StopAsk();
    WPARAM how = 9;
    LPARAM bytes = 0;
    Check(Told(&how, &bytes) && how == COM3_REC_DONE && GetTickCount() - t0 < 3000,
          "stop: at once, recorded");
    Check(bytes == 8, "the chunk waited for: taken at once (the replay's way, as before)");
}

static void TestFails()
{
    DWORD e = 0, err = 0;
    wchar_t bad[MAX_PATH];
    _snwprintf(bad, MAX_PATH, L"%sno folder\\rec.bin", s_dir);
    Com3Record(bad, 0, false, &e);
    WPARAM how = 9;
    LPARAM bytes = 0;
    Check(Told(&how, &bytes) && how == COM3_REC_FAILED && Com3RecFail(&err) == CRF_FILE && err,
          "a file that cannot be made: failed, F and its error");
    Com3Record(s_rec, GetCurrentProcessId(), true, &e);   // (no right to end it: it runs on)
    Check(Told(&how, &bytes) && how == COM3_REC_PANEL_ON && !Com3Recording() && !Com3Reads(),
          "the panel does not end: told, nothing recorded");
}

static void TestBridge()
{
    Replay(100);
    Check(Com3Bridge() && Com3Reads() && !Com3Recording(), "the bridge alone: reads, does not record");
    for (int i = 0; i < 300 && Com3Reads(); i++)
        Sleep(10);
    Check(!Com3Reads(), "the replay's end: the bridge ends");
    MSG m;
    Check(!PeekMessage(&m, s_w, kMsg, kMsg, PM_REMOVE), "the bridge's end: nothing told");
    ReplayFrames();
    Com3Bridge();
    for (int i = 0; i < 300 && Com3Reads(); i++)
        Sleep(10);
    VCan3 c;
    Com3Live(&c);
    char lines[256];
    int n = Com3GpsLines(lines, 255);
    lines[n > 0 ? n : 0] = 0;
    Check(c.frames == 3 && c.hasWheel && c.hasPos, "the frames decoded: the screen's copy");
    Check(strstr(lines, "@ANG,") && strstr(lines, "@,"), "the panel's lines made: our GPS gets them");
    ReplayFrames();
    Com3Bridge();
    for (int i = 0; i < 300 && Com3Reads(); i++)
        Sleep(10);
    Com3GpsClear();
    Check(Com3GpsLines(lines, 255) == 0, "cleared: none left");
    Replay(10000);
    Com3Bridge();
    DWORD t0 = GetTickCount();
    Com3Stop();
    Check(!Com3Reads() && GetTickCount() - t0 < 3000, "stopped and waited for");
    Com3Stop();   // (none: at once)
}

int main()
{
    GetCurrentDirectory(MAX_PATH, s_dir);
    wcscat(s_dir, L"\\obj\\com3_t\\");
    CreateDirectory(s_dir, NULL);
    _snwprintf(s_rec, MAX_PATH, L"%srec.bin", s_dir);
    s_w = CreateWindow(L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
    Com3Init(s_w, kMsg, s_dir);
    Com3Init(NULL, 0, L"x");   // (again: nothing)
    Check(!Com3Reads() && !Com3Recording(), "nothing reads at first");
    TestRecord();
    TestStop();
    TestFails();
    TestBridge();
    Check(!wcscmp(kCanPanelExe, L"\\ResidentFlash\\CAN\\can_panel.exe"), "the panel's place");
    DestroyWindow(s_w);
    printf("test_com3: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
