// wavclip.h - a WAV file an add-on asks VestaHome to play over the radio ("play", plugin-api.md 7.2, api 4; the user
// 2026-12-14: VestaTrip's event sounds - the CAN panel's files on the unit, or the user's): RIFF/WAVE, PCM 16 bit,
// mono or stereo, any rate; other chunks (LIST...) skipped; its samples scaled to a volume in place. Pure.
#pragma once

enum { kWavClipMax = 1024 * 1024 };   // the file's bytes at most (the panel's: up to ~670 KB)

struct WavClip {
    int   rate, ch;     // samples a second, channels (1, 2)
    char* data;         // the samples (inside the file's bytes), their bytes
    int   bytes;
};

// The file's bytes p (n): true - a PCM 16 bit clip (w set); false - not one
bool WavClipParse(char* p, int n, WavClip* w);
void WavClipScale(WavClip* w, int vol);   // its samples x vol / 100 (0..100)
int  WavClipMs(const WavClip* w);         // how long it plays
