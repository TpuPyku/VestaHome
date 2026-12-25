// OBD-II through a Bluetooth ELM327 adapter (a test, 2026-10-20), or a Wi-Fi one (2026-12-08: its socket, obdtcp.h;
// the same ELM327 dialogue). The unit's Bluetooth stack (iAnywhere, in the
// firmware) has a serial port over SPP: BTCELegacy.dll as \Drivers\BT\XCBTSER2 (COM12), loaded by the shell's
// Flc_Bluetooth_PowerOn. Asked to connect (its IOCTL 0x1B0324), the stack takes the device's address from
// HKLM\Drivers\BT\XCBTSER1 "BtAddress" (where the SDK's Flc_Bluetooth_Spp_SetAddr writes it). The adapter must be
// paired first (the proxy's BT_CMD_PAIR). The work is done in a thread of its own; the window learns of changes by
// a posted message.
#ifndef VESTA_OBD_H
#define VESTA_OBD_H

#include "obdinfo.h"   // ObdInfo, the values: below the driver and the answers' parser (obdtake.h)

// The device search not started while the adapter is being connected (the user 2026-12-08, VL9: «Найти» a second
// after the connect began - the radio's search broke the attempt): its button off, "идёт подключение к OBDII"
inline bool ObdSearchBlocked(int state) { return state == OBD_CONNECTING; }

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
bool ObdRefused();                                   // the last Bluetooth connect: reached, but it refused the link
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
