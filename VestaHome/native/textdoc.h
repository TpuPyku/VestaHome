// textdoc.h - a text file as lines, the text editor's document (textdoc.cpp; its screen: vh_textedit.inc). Read as
// UTF-8 (its BOM kept) or, not being UTF-8, the ANSI page; written back the same way with CRLF, the old file as .bak.
// "key=value" lines: the keyboard edits the value only. No screen, no shell: the shell reads the file (ReadAll) and
// says what happened.
#pragma once
#include <windows.h>

enum { kTdMax = 500, kTdLen = 400 };   // lines at most; a line's characters with its zero

enum TdRead { TD_OK, TD_LONG, TD_CUT };   // read whole; more than kTdMax lines; long lines cut (both: read only)

struct TextDoc {
    wchar_t* line[kTdMax];   // malloc'ed
    int      count;
    bool     bom, ansi;      // how it is written back: its UTF-8 BOM; the ANSI page, not UTF-8
    bool     ro;             // read only in part (TD_LONG, TD_CUT): never written back
};

void   TdFree(TextDoc* d);                    // no lines, its encoding forgotten (an empty new file: UTF-8, no BOM)
TdRead TdParse(TextDoc* d, char* text);      // the file's bytes with a zero (cut in place) into lines
bool   TdSave(const TextDoc* d, const wchar_t* path);   // false: not written, the old file kept (never on ro)

int  TdKeyLen(const wchar_t* s);   // "key=value": the key's length; 0 - not one (a comment, a section, a plain line)
// What the keyboard edits of line i: its value when it is key=value, else all of it (cap: with the zero)
void TdPart(const TextDoc* d, int i, wchar_t* buf, int cap);
bool TdPutPart(TextDoc* d, int i, const wchar_t* text);   // back into line i, its key kept; false: unchanged or no memory
bool TdInsert(TextDoc* d, int i, const wchar_t* s);       // a new line i, the rest one down; false: full or no memory
void TdDelete(TextDoc* d, int i);
