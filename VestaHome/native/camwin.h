// camwin.h - VestaHome: the rear view camera's window (camwin.cpp): in reverse, or shown by hand.
#pragma once

enum { TIMER_RVC = 8, kRvcMs = 250 };

// Every kRvcMs (and at once after RvcByHand): the reverse polled, the window shown or hidden, the guide lines drawn
// again when the wheel moved; invert: the trajectory bends the other way, lines: RVC_LINES_* (VestaCore vrvc.h)
void RvcTick(bool invert, int lines);
void RvcByHand(bool invert, int lines);   // shown out of reverse ("Настройки -> Автомобиль"): a tap or 20 s close it
void RvcHide();                           // closed now (VestaHome exits)
bool RvcShown();                          // the window is up: nothing goes over it
#ifndef UNDER_CE
void RvcFakeReverse();                    // the PC: R toggles a "reverse"
#endif
