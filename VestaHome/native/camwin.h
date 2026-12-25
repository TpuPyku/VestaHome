// camwin.h - VestaHome: the rear view camera's window (camwin.cpp): in reverse, or shown by hand.
#pragma once
#include <windows.h>

struct CamWinHost {   // what the window takes from VestaHome, given once (CamWinInit) - no names of the shell here
    HWND  wnd;                              // VestaHome's main window
    HFONT (*font)(int size, int weight);    // a font of its cache, never deleted while given out
    void  (*redraw)();                      // its whole frame drawn again
    void  (*videoPause)();                  // its video paused: the camera takes the screen
    void  (*reverseEnded)();                // a reverse ended: the phone's music sink shaken
    void  (*passes)(unsigned bits);         // the last reverses to be kept (camdelay.h)
};
void CamWinInit(const CamWinHost& host, unsigned passes);   // before the first RvcTick; passes: the reverses kept

enum { TIMER_RVC = 8, kRvcMs = 250 };

// Every kRvcMs (and at once after RvcByHand): the reverse polled, the window shown or hidden, the guide lines drawn
// again when the wheel moved; invert: the trajectory bends the other way, lines: RVC_LINES_* (VestaCore vrvc.h)
void RvcTick(bool invert, int lines, int delay);   // delay: camdelay.h's CD_*
void RvcByHand(bool invert, int lines, int delay);   // shown out of reverse ("Настройки -> Автомобиль"): a tap or 20 s close it
void RvcHide();                           // closed now (VestaHome exits)
bool RvcPasses();                         // "auto": this car's lever passes "R" - the delay on
bool RvcShown();                          // the window is up: nothing goes over it
#ifndef UNDER_CE
void RvcFakeReverse();                    // the PC: R toggles a "reverse"
#endif
