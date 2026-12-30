// obdtcp.h - a Wi-Fi ELM327 OBD2 adapter (the user 2026-12-08: "вифи адаптер обд"). Such an adapter is an access
// point of its own ("WiFi_OBDII", mostly open) with the adapter at 192.168.0.10, TCP port 35000 (some 23, some
// 192.168.1.10). The unit joins its network (Settings -> Wi-Fi: no internet over Wi-Fi meanwhile), obd.cpp opens the
// socket and talks the same ELM327 commands as over Bluetooth (ObdConnect with "192.168.0.10:35000").
#pragma once
#include <windows.h>

enum { kObdTcpPort = 35000 };
#define OBD_TCP_DEFAULT L"192.168.0.10:35000"

// "192.168.0.10:35000" or "192.168.0.10" (port 35000) -> the address (host order) and the port; false: not one
bool ObdTcpAddr(const char* s, unsigned long* ip, int* port);
// The unit's address ("" none yet) in the adapter's network: the same first three numbers (its /24)
bool ObdTcpSameNet(const char* unitIp, unsigned long ip);
// The addresses to try in the unit's network, in order: the one set (when it is in that /24), then the usual ones -
// .10:35000 (most), .10:23, .10:30000 (PLX KiWi), .74:23 (OBDKey); the count, 0: the unit has no address yet
enum { kObdTcpCands = 5 };
int ObdTcpCands(const char* unitIp, const char* set, char (*out)[24]);

// The socket (one at a time, as btrf.h's channel; WSAStartup done by the program)
bool ObdTcpOpen(unsigned long ip, int port, int ms);   // connected within ms; false: refused, nobody, no time
int  ObdTcpRead(char* buf, int cap, int waitMs);       // the bytes come (0 none in time), -1 closed
bool ObdTcpWrite(const char* p, int n);
void ObdTcpClose();

// The Wi-Fi adapter's step, asked once a second by VestaHome's window
enum { OWA_NONE, OWA_CONNECT, OWA_STOP };
enum { kObdWifiRetryMs = 15000 };   // a connect failed: the next one after that long (since the last one began)
struct ObdWifiIn {
    bool  on;        // the user's switch (ini obd.wifi)
    bool  netUp;     // Wi-Fi connected, its address in the adapter's network (ObdTcpSameNet)
    bool  tcp;       // the OBD link (now or last) is this one, not Bluetooth's
    bool  busy;      // the link connecting or connected, not being stopped
    bool  gone;      // the link's thread ended (its socket or port closed)
    DWORD sinceTry;  // ms since our last connect began (a large number: none yet)
};
int ObdWifiStep(const ObdWifiIn& in);   // OWA_*
