// textfile.h - a whole file into memory and its UTF-8 lines (textfile.cpp): the shell's and the modules' configs,
// lists and pictures. A lower module: it includes none of the shell.
#pragma once
#include <windows.h>

// Whole file into a malloc'ed buffer with a terminating zero; NULL if it can't be read.
char* ReadAll(const wchar_t* path, DWORD* size);
// The text of ReadAll's buffer: past its UTF-8 BOM.
char* Utf8Text(char* buf);
// The next line of a UTF-8 text (Utf8Text) into `line` ("" when it does not fit); false at the end. The text is cut
// at its '\n's.
bool NextUtf8Line(char** p, wchar_t* line, int cap);
