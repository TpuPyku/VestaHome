// test_obdtcp.cpp - the Wi-Fi ELM327 adapter (obdtcp.h) on the PC: its address read, the step of VestaHome's window,
// the socket against a fake adapter listening on this PC's loopback, and obd.cpp's whole ELM327 dialogue over it
// (ObdConnect with "127.0.0.1:<port>": the same polls as over Bluetooth, the values in ObdInfo) - test_obdtcp.bat.
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "obdtcp.h"
#include "obd.h"

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void Log(const wchar_t*, ...)
{
}

static void TestAddr()
{
    unsigned long ip = 7;
    int port = 9;
    Check(ObdTcpAddr("192.168.0.10:35000", &ip, &port) && ip == 0xC0A8000A && port == 35000, "address and port");
    Check(ObdTcpAddr("192.168.1.10:23", &ip, &port) && ip == 0xC0A8010A && port == 23, "another adapter's: port 23");
    Check(ObdTcpAddr(" 10.0.0.2 ", &ip, &port) && ip == 0x0A000002 && port == kObdTcpPort,
          "no port: 35000; spaces around it");
    Check(ObdTcpAddr("0.0.0.1:1", &ip, &port) && ip == 1 && port == 1 &&
          ObdTcpAddr("255.255.255.255:65535", &ip, &port) && ip == 0xFFFFFFFF && port == 65535, "the edges");
    static const char* kBad[] = { "", "192.168.0", "192.168.0.256", "1.2.3.4.5", "1..2.3", "a.b.c.d", "1.2.3.4:",
                                  "1.2.3.4:0", "1.2.3.4:65536", "1.2.3.4:35x", "A4:E2:87:98:D6:9F", "1.2.3.4 x",
                                  "1.2.3.1234", "1.2.3.0255", "1.2.3.4:035000" };   // (no more than 3 / 5 digits)
    int taken = 0;
    for (int i = 0; i < (int)(sizeof(kBad) / sizeof(kBad[0])); i++)
        taken += ObdTcpAddr(kBad[i], &ip, &port);
    Check(taken == 0, "not an address (a Bluetooth one neither): none taken");
    Check(!ObdTcpAddr(NULL, &ip, &port), "none at all");
}

static void TestSameNet()
{
    Check(ObdTcpSameNet("192.168.0.11", 0xC0A8000A), "the adapter's network");
    Check(!ObdTcpSameNet("192.168.1.11", 0xC0A8000A), "another network (a phone's hotspot)");
    Check(!ObdTcpSameNet("", 0xC0A8000A) && !ObdTcpSameNet("x", 0xC0A8000A), "no address yet");
}

// The addresses tried in the unit's network: the one set (or found before), then the usual ones
static void TestCands()
{
    char c[kObdTcpCands][24];
    Check(ObdTcpCands("192.168.0.11", "192.168.0.10:35000", c) == 4 && !strcmp(c[0], "192.168.0.10:35000") &&
          !strcmp(c[1], "192.168.0.10:23") && !strcmp(c[2], "192.168.0.10:30000") && !strcmp(c[3], "192.168.0.74:23"),
          "cands: the set one first, no repeats");
    Check(ObdTcpCands("192.168.0.11", "192.168.0.5:99", c) == 5 && !strcmp(c[0], "192.168.0.5:99") &&
          !strcmp(c[1], "192.168.0.10:35000"), "cands: another one set");
    Check(ObdTcpCands("192.168.1.5", "192.168.0.10:35000", c) == 4 && !strcmp(c[0], "192.168.1.10:35000"),
          "cands: the unit in another network - its own addresses");
    Check(ObdTcpCands("192.168.0.10", "", c) == 1 && !strcmp(c[0], "192.168.0.74:23"), "cands: never the unit itself");
    Check(!ObdTcpCands("", "192.168.0.10:35000", c) && !ObdTcpCands("x", "192.168.0.10", c), "cands: no address yet");
}

static ObdWifiIn In(bool on, bool netUp, bool tcp, bool busy, bool gone, DWORD since)
{
    ObdWifiIn in = { on, netUp, tcp, busy, gone, since };
    return in;
}

static void TestStep()
{
    Check(ObdWifiStep(In(true, true, true, false, true, 100000)) == OWA_CONNECT, "on, in its network: connect");
    Check(ObdWifiStep(In(true, true, false, false, true, 100000)) == OWA_CONNECT, "after a Bluetooth link: connect");
    Check(ObdWifiStep(In(true, false, true, false, true, 100000)) == OWA_NONE, "not in its network: wait");
    Check(ObdWifiStep(In(true, true, true, false, false, 100000)) == OWA_NONE, "the last link still closing: wait");
    Check(ObdWifiStep(In(true, true, true, false, true, kObdWifiRetryMs - 1)) == OWA_NONE &&
          ObdWifiStep(In(true, true, true, false, true, kObdWifiRetryMs)) == OWA_CONNECT, "again after 15 s");
    Check(ObdWifiStep(In(true, true, true, true, false, 100000)) == OWA_NONE, "connected: nothing");
    Check(ObdWifiStep(In(true, false, true, true, false, 0)) == OWA_STOP, "its network left: stop (no FIN comes)");
    Check(ObdWifiStep(In(true, true, false, true, false, 100000)) == OWA_STOP, "a Bluetooth link: stopped first");
    Check(ObdWifiStep(In(false, true, true, true, false, 100000)) == OWA_STOP, "switched off: stop");
    Check(ObdWifiStep(In(false, true, false, true, false, 100000)) == OWA_NONE, "off: Bluetooth's link left alone");
    Check(ObdWifiStep(In(false, true, true, false, true, 100000)) == OWA_NONE, "off and closed: nothing");
}

// ---- the fake adapter: ELM327 v1.5 on the loopback; each command answered with its echo off, then the prompt

static SOCKET s_listen = INVALID_SOCKET;
static volatile LONG s_cmds;          // commands heard
static volatile bool s_hangUp;        // close the link after the next command
static volatile bool s_notElm;        // something else answers there
static char s_heard[512];

static const char* Reply(const char* cmd)
{
    if (s_notElm)
        return "?";
    static const char* const kAns[][2] = { { "ATZ", "\r\rELM327 v1.5" }, { "ATI", "ELM327 v1.5" },
                                           { "ATRV", "12.6V" }, { "010C", "41 0C 0B B8" }, { "010D", "41 0D 3C" },
                                           { "0105", "41 05 5A" }, { "0101", "41 01 81 07 65 04" },
                                           { "0100", "41 00 BE 3E B8 11" } };
    for (int i = 0; i < (int)(sizeof(kAns) / sizeof(kAns[0])); i++)
        if (!strcmp(cmd, kAns[i][0]))
            return kAns[i][1];
    return !strncmp(cmd, "AT", 2) ? "OK" : "NO DATA";
}

static void Serve(SOCKET c)
{
    char cmd[32];
    int n = 0;
    for (;;) {
        char ch;
        if (recv(c, &ch, 1, 0) != 1)
            return;
        if (ch != '\r') {
            if (n < 31)
                cmd[n++] = ch;
            continue;
        }
        cmd[n] = 0;
        n = 0;
        InterlockedIncrement((LONG*)&s_cmds);
        if (strlen(s_heard) + strlen(cmd) + 2 < sizeof(s_heard)) {
            strcat(s_heard, cmd);
            strcat(s_heard, ",");
        }
        if (s_hangUp)
            return;
        char out[64];
        int k = _snprintf(out, 63, "%s\r\r>", Reply(cmd));
        send(c, out, k, 0);
    }
}

static DWORD WINAPI FakeElm(LPVOID)
{
    for (;;) {
        SOCKET c = accept(s_listen, NULL, NULL);
        if (c == INVALID_SOCKET)
            return 0;
        Serve(c);
        closesocket(c);
    }
}

static int Bound(SOCKET s)   // s bound to a free port of the loopback: that port
{
    sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    bind(s, (sockaddr*)&a, sizeof(a));
    int len = sizeof(a);
    getsockname(s, (sockaddr*)&a, &len);
    return ntohs(a.sin_port);
}

static int Listen()
{
    s_listen = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    int port = Bound(s_listen);
    listen(s_listen, 2);
    CreateThread(NULL, 0, FakeElm, NULL, 0, NULL);
    return port;
}

static int FreePort()   // a port nobody listens on
{
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    int port = Bound(s);
    closesocket(s);
    return port;
}

static int ReadPrompt(char* out, int cap)   // up to the prompt '>' (2 s): the bytes read
{
    int n = 0;
    DWORD t0 = GetTickCount();
    while (GetTickCount() - t0 < 2000 && (n == 0 || out[n - 1] != '>')) {
        int k = ObdTcpRead(out + n, cap - 1 - n, 300);
        if (k < 0)
            break;
        n += k;
    }
    out[n] = 0;
    return n;
}

static void TestSocket(int port)
{
    Check(ObdTcpRead(NULL, 0, 0) == -1 && !ObdTcpWrite("x", 1), "no socket: read and write fail");
    Check(!ObdTcpOpen(0x7F000001, FreePort(), 2000), "nobody listens: refused");
    DWORD t0 = GetTickCount();
    Check(!ObdTcpOpen(0x0AFFFF01, 35000, 300), "an address nobody answers: false");
    Check(GetTickCount() - t0 < 1500, "...within its time");
    Check(ObdTcpOpen(0x7F000001, port, 2000), "the adapter: connected");
    char b[128];
    Check(ObdTcpRead(b, sizeof(b), 100) == 0, "nothing said: 0 bytes in time");
    Check(ObdTcpWrite("ATI\r", 4), "a command sent");
    Check(ReadPrompt(b, sizeof(b)) > 0 && !strcmp(b, "ELM327 v1.5\r\r>"), "its answer up to the prompt");
    s_hangUp = true;
    ObdTcpWrite("ATZ\r", 4);
    int r = 0;
    for (int i = 0; i < 10 && r == 0; i++)
        r = ObdTcpRead(b, sizeof(b), 300);
    Check(r == -1, "the adapter hung up: -1");
    Check(!ObdTcpWrite("ATZ\r", 4) && ObdTcpRead(b, sizeof(b), 0) == -1, "...the socket closed by us too");
    s_hangUp = false;
    ObdTcpClose();
    Check(ObdTcpRead(b, sizeof(b), 0) == -1, "closed: -1");
    ObdTcpClose();   // (twice: nothing)
}

static bool WaitFor(bool (*cond)(), DWORD ms)
{
    DWORD t0 = GetTickCount();
    while (!cond() && GetTickCount() - t0 < ms)
        Sleep(50);
    return cond();
}

static bool Polled()
{
    ObdInfo o;
    ObdGet(&o);
    return o.state == OBD_ON && o.rpm >= 0 && o.mil >= 0;
}

static bool Failed()
{
    ObdInfo o;
    ObdGet(&o);
    return o.state == OBD_FAILED;
}

static void TestDialogue(int port)   // obd.cpp over the socket: the same ELM327 dialogue as over Bluetooth
{
    ObdInit(NULL, 0, Log);
    char addr[32];
    _snprintf(addr, 31, "127.0.0.1:%d", port);
    addr[31] = 0;
    s_heard[0] = 0;
    ObdConnect(addr);
    Check(ObdOverTcp(), "the link is the Wi-Fi one");
    Check(WaitFor(Polled, 8000), "connected and polled");
    ObdInfo o;
    ObdGet(&o);
    Check(o.rpm == 750 && o.speed == 60 && o.coolant == 50, "the engine's values (0B B8 / 4, 3C, 5A - 40)");
    Check(o.mil == 1 && o.dtcs == 1 && !wcscmp(o.volt, L"12.6V"), "the lamp, the codes, the adapter's voltage");
    Check(o.load == -1, "a PID the car does not answer: -1");
    Check(!strncmp(s_heard, "ATZ,ATE0,ATL0,ATI,ATSP0,0100,ATH1,0100,ATH0,010C,", 49), "the start's commands, the poll");
    ObdStop();
    Check(ObdGone(), "stopped: the link closed");
    ObdGet(&o);
    Check(o.state == OBD_IDLE, "idle");
    _snprintf(addr, 31, "127.0.0.1:%d", FreePort());
    ObdConnect(addr);
    Check(WaitFor(Failed, 8000) && ObdGone(), "nobody at the address: failed, the thread ended");
    s_notElm = true;
    s_heard[0] = 0;
    _snprintf(addr, 31, "127.0.0.1:%d", port);
    ObdConnect(addr);
    Check(WaitFor(Failed, 8000) && WaitFor(ObdGone, 1000), "not an ELM327: failed at once");
    Check(!strstr(s_heard, "010C"), "...and never polled");
    s_notElm = false;
    ObdConnect("A4:E2:87:98:D6:9F");
    Check(!ObdOverTcp(), "a Bluetooth address: not the Wi-Fi link");
    ObdStop();
}

// The device search not started while the adapter is being connected (the user 2026-12-08, VL9: «Найти» tapped a
// second after the connect began - the radio's search broke the attempt)
static void TestSearchBlocked()
{
    Check(ObdSearchBlocked(OBD_CONNECTING), "search: blocked while connecting");
    Check(!ObdSearchBlocked(OBD_IDLE) && !ObdSearchBlocked(OBD_ON) && !ObdSearchBlocked(OBD_FAILED),
          "search: allowed otherwise");
}

int main()
{
    TestSearchBlocked();
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    TestAddr();
    TestSameNet();
    TestCands();
    TestStep();
    int port = Listen();
    TestSocket(port);
    TestDialogue(port);
    printf("test_obdtcp: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
