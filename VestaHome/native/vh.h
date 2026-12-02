// vh.h - VestaHome: what its modules (the .cpp files beside home.cpp) take from the shell (home.cpp and its
// vh_*.inc parts, one translation unit). Each module includes this and its own header; the shell includes both.
#pragma once
#include <windows.h>

#define Redraw() RedrawFrom(__FILE__, __LINE__)
void  RedrawFrom(const char* file, int line);   // the whole frame drawn again (vh_frame.inc; who asked: the load line)
void  VLog(const wchar_t* fmt, ...);             // a line of VestaHome.log (home.cpp)
HWND  VhWnd();                                   // VestaHome's main window
HFONT Font(int size, int weight);                // a font of the cache, never deleted while given out (vh_draw.inc)
void  VidPauseForAudio();                        // the video paused: something else takes the screen (vh_video.inc)
void  BtKickReverseEnded();                      // a reverse ended: the phone's music sink shaken (vh_sources.inc)
