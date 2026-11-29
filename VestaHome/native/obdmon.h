// obdmon.h - listening to one CAN ID through the ELM327 (the user 2026-11-29: the body bus's IDs found by reading the
// CAN module's firmware and the Demacr adapter's - PROJECT "ID кузовной шины" - checked against what the car does).
// The poll stops; ATH1 (the ID shown), ATCAF0 (the 8 data bytes as they are), ATCRA <id> (only that ID: a clone's
// buffer overflows at 500 kbit/s with ATMA unfiltered - "BUFFER FULL"), ATMA. Each frame line goes with its ms into a
// recording on the removable media, the user's marks ("дверь", "руль"...) into <recording>_marks.txt beside it.
// The pure part: the lines, the frames, the recording's text (obd.cpp's thread reads the adapter and writes the file).
#pragma once
#include <windows.h>

enum { kObdMonIds = 10 };
const int* ObdMonIds();   // the IDs offered: those of PROJECT "ID кузовной шины"

struct ObdFrame { int id; int n; unsigned char b[8]; };   // id -1: the line had no header (ATH0)
enum { OML_NONE, OML_FRAME, OML_FULL, OML_STOPPED, OML_OTHER };
// One line of ATMA's output: "5D7 12 34 56 78 9A BC DE F0", "5D7123456789ABCDEF0" (ATS0), "12 34" (ATH0) - a frame
// into f; "BUFFER FULL", "STOPPED"; OML_OTHER the rest ("?", "CAN ERROR", "<RX ERROR", more than 8 bytes)
int ObdMonLine(const char* line, ObdFrame* f);
void ObdFrameText(const ObdFrame* f, int id, char* out, int cap);   // "5D7 12 34" (id: the filter's, no header)
void ObdMonCmd(char* out, int cap, int id);                          // "ATCRA 5D7"
bool ObdMonHex(const wchar_t* s, int* id);                           // typed "5d7" / "0x5D7" -> 0..0x7FF

// The adapter's bytes into lines (CR, LF and the prompt '>' end one)
struct ObdLines { char s[80]; int n; bool done, over; };
bool ObdLinePut(ObdLines* l, char c);   // true: a line ended, its text in s (over: it was longer, cut)

// The listening's state: fed the adapter's bytes, it counts and keeps the recording's lines until written
enum { kObdMonRec = 4096, kObdMonFlush = 2048 };
enum { OMF_RESTART = 1, OMF_NEW = 2, OMF_SAY = 4 };   // ATMA ended (a prompt): again; a new frame; a line to log (say)
struct ObdMon {
    int id;
    ObdLines line;
    unsigned long frames, fulls, others, lost;   // lost: frames with no room in rec
    char last[40];                               // the last frame
    char say[96];
    char rec[kObdMonRec];
    int  recN;
};
void ObdMonInit(ObdMon* m, int id);
int ObdMonFeed(ObdMon* m, const char* b, int n, DWORD ms);   // OMF_*

// The recording's files: obd_5D7_261129_142305.txt and obd_5D7_261129_142305_marks.txt
void ObdMonName(wchar_t* out, int cap, int id, const SYSTEMTIME* t);
void ObdMonMarkPath(wchar_t* out, int cap, const wchar_t* rec);
enum { OMK_DOOR, OMK_WHEEL, OMK_BELT, OMK_LIGHT, OMK_HANDBRAKE, OMK_DRIVE, OMK_COUNT };
const wchar_t* ObdMonMarkName(int kind);                       // "дверь"
void ObdMonMarkLine(char* out, int cap, DWORD ms, int kind);   // "12345 door\r\n"
