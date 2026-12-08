// OBD-II through a Bluetooth ELM327 adapter (a test, 2026-10-20), or a Wi-Fi one (2026-12-08: its socket, obdtcp.h;
// the same ELM327 dialogue). The unit's Bluetooth stack (iAnywhere, in the
// firmware) has a serial port over SPP: BTCELegacy.dll as \Drivers\BT\XCBTSER2 (COM12), loaded by the shell's
// Flc_Bluetooth_PowerOn. Asked to connect (its IOCTL 0x1B0324), the stack takes the device's address from
// HKLM\Drivers\BT\XCBTSER1 "BtAddress" (where the SDK's Flc_Bluetooth_Spp_SetAddr writes it). The adapter must be
// paired first (the proxy's BT_CMD_PAIR). The work is done in a thread of its own; the window learns of changes by
// a posted message.
#ifndef VESTA_OBD_H
#define VESTA_OBD_H

enum { OBD_IDLE, OBD_CONNECTING, OBD_ON, OBD_FAILED };
enum { kObdLines = 5, kObdDtcMax = 16 };
// the trouble codes (ObdReadDtc / ObdClearDtc): asked, being read, read (dtcN of them), being cleared, failed
enum { OBD_DTC_NONE, OBD_DTC_READING, OBD_DTC_READ, OBD_DTC_CLEARING, OBD_DTC_FAILED };

// The device search not started while the adapter is being connected (the user 2026-12-08, VL9: «Найти» a second
// after the connect began - the radio's search broke the attempt): its button off, "идёт подключение к OBDII"
inline bool ObdSearchBlocked(int state) { return state == OBD_CONNECTING; }

struct ObdInfo {
    int     state;                    // OBD_*
    wchar_t lines[kObdLines][96];     // the last steps, oldest first
    int     rpm, speed, coolant;      // -1 = no answer (yet)
    int     load, throttle;           // %: the engine's load (0104), the throttle (0111)
    int     intake, ambient;          // °C: the intake air (010F), outside (0146)
    int     fuel;                     // %: the tank (012F)
    int     maf100;                   // the air flow, g/s x 100 (0110): the fuel burnt
    int     mil, dtcs;                // "Check engine" on 1 / off 0, the trouble codes stored (0101)
    wchar_t volt[12];                 // ATRV: the adapter's supply voltage, "" none
    int     dtcState, dtcN;           // OBD_DTC_*; the codes read (03)
    char    dtc[kObdDtcMax][6];       // "P0133"
    int     monId;                    // listening to this CAN ID (ObdMonStart), -1 polling
    unsigned long monFrames, monFulls;  // its frames, its "BUFFER FULL" / "STOPPED"
    char    monLast[40];              // its last frame: "5D7 12 34 56 78 9A BC DE F0"
};

typedef void (*ObdLogFn)(const wchar_t* fmt, ...);

void ObdInit(HWND notify, UINT msg, ObdLogFn log);   // msg is posted when ObdInfo changed
// The address also given the way the shell's SDK does it (Flc_Bluetooth_Spp_SetAddr, through the Bluetooth proxy):
// the stack first asks its device chooser for 5 s, only then reads XCBTSER1. Returns the SDK's result, -1 none.
typedef int (*ObdSppAddrFn)(const char* addr);
void ObdSetSppAddrFn(ObdSppAddrFn fn);
// "A4:E2:87:98:D6:9F" (Bluetooth) or "192.168.0.10:35000" (a Wi-Fi adapter, obdtcp.h): connect and poll until ObdStop
void ObdConnect(const char* addr);
bool ObdOverTcp();                                   // the address given last is a Wi-Fi adapter's
void ObdStop();
// Its thread ended (or none): the link fully closed (the port released). Bluetooth goes back to the phone only then
// (the user 2026-11-29: the phone's connect while the adapter's link was closing - the phone gone until a reboot).
bool ObdGone();
bool ObdStopping();                                  // asked to stop, its thread still closing the link
// Listening to one CAN ID (obdmon.h) while connected: the poll stops, each frame with its ms since t0 into the file
// path (made anew); ObdMonStop - the adapter's settings back, the poll again. Asked again with another ID meanwhile:
// that one from then on, into the new file.
void ObdMonStart(int id, const wchar_t* path, DWORD t0);
void ObdMonStop();
void ObdGet(ObdInfo* out);
void ObdReadDtc();                                   // the stored trouble codes (03), between two polls
void ObdClearDtc();                                  // clear them and the lamp (04), then read them again
// "43 02 01 33 01 71" (CAN; "0: ..." lines when long) or "43 01 33 00 00 00 00" lines (the older buses) -> the codes;
// -1 when the answer is not one
int ObdParseDtc(const char* r, char (*out)[6], int maxN);

#endif
