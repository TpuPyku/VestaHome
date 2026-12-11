// pngwrite.h - a minimal PNG writer (pngwrite.cpp; the PC's skin export, VestaHomePC.exe /export): 8-bit RGB or
// RGBA, deflate "stored" blocks - no compression.
#pragma once
#include <windows.h>

// px: h rows of w pixels, ch bytes each (3: RGB, 4: RGBA); false - not written
bool WritePng(const wchar_t* path, const unsigned char* px, int w, int h, int ch);
