// obdtcp.cpp - the Wi-Fi ELM327 adapter's address, its socket, the window's step (obdtcp.h)
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "obdtcp.h"
#include "vsock.h"

// One number of 1..maxDigits digits at *p, up to max; p moved past it
static bool Num(const char** p, int maxDigits, unsigned long max, unsigned long* v)
{
    int n = 0;
    *v = 0;
    while (**p >= '0' && **p <= '9' && n < maxDigits) {
        *v = *v * 10 + (**p - '0');
        (*p)++;
        n++;
    }
    return n > 0 && *v <= max && !(**p >= '0' && **p <= '9');
}

static bool Dotted(const char** s, unsigned long* a)   // "192.168.0.10"
{
    unsigned long v;
    *a = 0;
    for (int i = 0; i < 4; i++) {
        if (!Num(s, 3, 255, &v) || (i < 3 && *(*s)++ != '.'))
            return false;
        *a = *a << 8 | v;
    }
    return true;
}

static bool PortEnd(const char* s, unsigned long* p)   // ":35000" or nothing, then only spaces
{
    if (*s == ':' && (s++, !Num(&s, 5, 65535, p) || !*p))
        return false;
    while (*s == ' ')
        s++;
    return !*s;
}

bool ObdTcpAddr(const char* s, unsigned long* ip, int* port)
{
    if (!s)
        return false;
    while (*s == ' ')
        s++;
    unsigned long a, p = kObdTcpPort;
    if (!Dotted(&s, &a) || !PortEnd(s, &p))
        return false;
    *ip = a;
    *port = (int)p;
    return true;
}

bool ObdTcpSameNet(const char* unitIp, unsigned long ip)
{
    unsigned long u;
    int port;
    return ObdTcpAddr(unitIp, &u, &port) && (u >> 8) == (ip >> 8);
}

int ObdTcpCands(const char* unitIp, const char* set, char (*out)[24])
{
    static const struct { unsigned long host; int port; } kUsual[] = { { 10, kObdTcpPort }, { 10, 23 }, { 10, 30000 },
                                                                        { 74, 23 } };
    unsigned long unit, own;
    int port, ownPort;
    if (!ObdTcpAddr(unitIp, &unit, &port))
        return 0;
    int n = 0;
    bool useSet = ObdTcpAddr(set, &own, &ownPort) && (own >> 8) == (unit >> 8);
    if (useSet)
        _snprintf(out[n++], 24, "%lu.%lu.%lu.%lu:%d", own >> 24, own >> 16 & 255, own >> 8 & 255, own & 255, ownPort);
    for (int i = 0; i < (int)(sizeof(kUsual) / sizeof(kUsual[0])); i++) {
        unsigned long a = (unit & 0xFFFFFF00) | kUsual[i].host;
        if (a != unit && !(useSet && a == own && kUsual[i].port == ownPort))
            _snprintf(out[n++], 24, "%lu.%lu.%lu.%lu:%d", a >> 24, a >> 16 & 255, a >> 8 & 255, a & 255, kUsual[i].port);
    }
    return n;
}

// ---- the socket

static SOCKET s_sock = INVALID_SOCKET;

static bool Wait(SOCKET s, bool write, int ms)   // readable (or writable) within ms; false: no time, an error
{
    fd_set f, e;
    FD_ZERO(&f);
    FD_ZERO(&e);
    FD_SET(s, &f);
    FD_SET(s, &e);
    timeval tv = { ms / 1000, (ms % 1000) * 1000 };
    return VSockSelect(write ? NULL : &f, write ? &f : NULL, &e, &tv) > 0 && FD_ISSET(s, &f) && !FD_ISSET(s, &e);
}

bool ObdTcpOpen(unsigned long ip, int port, int ms)
{
    ObdTcpClose();
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET)
        return false;
    u_long nb = 1;   // (a connect that waits for its time only: an adapter not there answers nothing)
    ioctlsocket(s, FIONBIO, &nb);
    sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons((u_short)port);
    a.sin_addr.s_addr = htonl(ip);
    if ((VSockConnect(s, (sockaddr*)&a, sizeof(a)) && WSAGetLastError() != WSAEWOULDBLOCK) || !Wait(s, true, ms)) {
        closesocket(s);
        return false;
    }
    BOOL nd = TRUE;   // (each command a few bytes: sent at once)
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char*)&nd, sizeof(nd));
    BOOL ka = TRUE;   // (the adapter unplugged says no goodbye)
    setsockopt(s, SOL_SOCKET, SO_KEEPALIVE, (const char*)&ka, sizeof(ka));
    s_sock = s;
    return true;
}

int ObdTcpRead(char* buf, int cap, int waitMs)
{
    if (s_sock == INVALID_SOCKET)
        return -1;
    if (!Wait(s_sock, false, waitMs))
        return 0;
    int n = VSockRecv(s_sock, buf, cap);
    if (n > 0)
        return n;
    ObdTcpClose();   // (0: the adapter closed it)
    return -1;
}

bool ObdTcpWrite(const char* p, int n)
{
    DWORD t0 = GetTickCount();
    while (n > 0 && s_sock != INVALID_SOCKET && GetTickCount() - t0 < 2000) {
        int k = VSockSend(s_sock, p, n);
        if (k > 0) {
            p += k;
            n -= k;
        } else if (WSAGetLastError() != WSAEWOULDBLOCK) {
            ObdTcpClose();
            return false;
        } else {
            Wait(s_sock, true, 100);
        }
    }
    return n == 0 && s_sock != INVALID_SOCKET;
}

void ObdTcpClose()
{
    if (s_sock != INVALID_SOCKET)
        closesocket(s_sock);
    s_sock = INVALID_SOCKET;
}

// ---- the window's step

static int BusyStep(const ObdWifiIn& in)   // a link up: ours left (switched off, its network gone: no FIN comes -
{                                         // the reads only wait), Bluetooth's stopped for ours
    if (in.tcp)
        return in.on && in.netUp ? OWA_NONE : OWA_STOP;
    return in.on ? OWA_STOP : OWA_NONE;
}

int ObdWifiStep(const ObdWifiIn& in)
{
    if (in.busy)
        return BusyStep(in);
    return in.on && in.gone && in.netUp && in.sinceTry >= kObdWifiRetryMs ? OWA_CONNECT : OWA_NONE;
}
