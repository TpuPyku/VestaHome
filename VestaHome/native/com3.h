// com3.h - the CAN panel's COM3 read by VestaHome (com3.cpp; canrec.h its pure parts): one thread at a time - the
// recording (the panel ended first, COM3 raw into a file for kCanRecMs, the panel started again after) or the bridge
// alone (the panel off: its GPS and wheel lines from COM3 to COM4 / COM5 / COM7, the navigators keep their GPS) - and
// the values decoded meanwhile (VestaCore vcan3), our own GPS's lines. When to run which, the marks, the screen and
// the boot job are the shell's (vh_canrec.inc).
#pragma once
#include <windows.h>
#include "vcan3.h"

enum { COM3_REC_FAILED, COM3_REC_DONE, COM3_REC_PANEL_ON };   // the recording's end (the message's wParam)

// Before the first thread: wnd told of a recording's end as msg (wParam COM3_REC_*, lParam the bytes); exeDir: the
// exe's folder (the PC plays com3_replay.bin from there). Again: nothing.
void Com3Init(HWND wnd, UINT msg, const wchar_t* exeDir);

bool Com3Reads();       // a thread of ours reads COM3 (the bridge or the recording)
bool Com3Recording();   // the recording
bool Com3Bridge();      // the bridge alone started; false: no thread
// The recording into path started: panelPid (0: not running) ended first, the panel started after when panelBack;
// false: no thread (err its GetLastError)
bool Com3Record(const wchar_t* path, DWORD panelPid, bool panelBack, DWORD* err);
void Com3StopAsk();     // the recording's "stop"
void Com3Stop();        // told to stop and waited for (3 s at most): COM3 let go

DWORD Com3RecStart();   // the recording's start (GetTickCount)
DWORD Com3RecBytes();   // read so far
int   Com3RecFail(DWORD* err);   // why it failed (canrec.h CRF_*) and its GetLastError

void Com3Live(VCan3* c);                 // the values decoded so far (a copy)
int  Com3GpsLines(char* buf, int cap);   // our GPS's lines from the bridge (vgps GpsSourceFn: its thread)
void Com3GpsClear();                     // the lines left from a thread before: dropped

extern const wchar_t kCanPanelExe[];     // \ResidentFlash\CAN\can_panel.exe (Init.exe starts it from there)
