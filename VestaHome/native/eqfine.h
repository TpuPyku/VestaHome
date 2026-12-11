// eqfine.h - the fine equalizer's own part (eqfine.cpp; VestaCore veq does the filtering): the BASS channels it
// filters (the music player's, the internet radio's), a slider's value, its label, the presets. The settings, the
// MCU's coarse bands, the add-ons and the screen are the shell's (vh_eq.inc).
#pragma once
#include <windows.h>
#include "veq.h"   // VestaCore: EQ_BANDS, EQ_MAX

enum { EQ_CHAN_PLAYER, EQ_CHAN_RADIO, EQ_CHANS };

// A new BASS channel (of the loaded bass.dll) filtered with gains g, always (flat - untouched); false: not one to
// filter (not 16-bit, not 1-2 channels, no BASS).
bool EqChanAttach(DWORD chan, int which, const int* g);
void EqChanGains(const int* g);   // new gains: every channel attached

// The value at y of a slider from top (+EQ_MAX) down h (-EQ_MAX): tenths of a dB in 0.5 dB steps
int  EqSliderValue(int y, int top, int h);
void EqGainLabel(int g, wchar_t* v, int cap);   // a gain shown: "+1,5", "-0,5", "+3", "0"

enum { EQ_PRESETS = 5 };
const wchar_t* EqPresetName(int p);
const int*     EqPresetGains(int p);   // EQ_BANDS gains
