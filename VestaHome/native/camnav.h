// camnav.h - the speed camera base VestaHome downloads (the user 2026-12-02: openSpeedcam, as OSMapsCE's PC loader
// takes it - offline/speedcams.py): newnavitel.blogspot.com's open file per country on Google Drive, cp1251 CSV
// "IDX,X,Y,TYPE,SPEED,DirType,Direction" (X lon, Y lat) coded by New Navitel (a kind's subtype in SPEED). Only the
// cameras are written to speedcam.txt, the same columns, TYPE and limit decoded (speedcams.write_speedcam's lines).
// Pure: the download itself is vh_camdl.inc's.
#pragma once

enum { CN_RU, CN_BY, CN_UA, CN_KZ, CN_COUNT };   // the countries with an open file (their order on the screen)
struct CamNavCountry { const char* code; const wchar_t* name; const char* driveId; };
extern const CamNavCountry kCamNavCountries[CN_COUNT];

// The camera kinds to keep (a mask): static ones (TYPE 1, 4 and 101's radar complexes, lane cameras), red-light (3),
// mobile ambushes (5)
enum { CAMK_SPEED = 1, CAMK_LIGHT = 2, CAMK_AMBUSH = 4, CAMK_ALL = 7 };

extern const char kCamNavHeader[];   // speedcam.txt's first line (CR LF)

int  CamNavMask(const wchar_t* list);                     // "RU,BY" -> the countries' bits; unknown codes ignored
void CamNavList(int mask, wchar_t* out, int cap);         // the bits -> "RU,BY" (whole codes that fit)
void CamNavNames(int mask, wchar_t* out, int cap);        // the bits -> "Россия, Беларусь" (whole names that fit)
void CamNavUrl(int country, char* url, int cap);          // its file's address

bool CamNavCamera(int kind, int speed, int* type, int* limit);   // speedcams.camera: false - not a camera
int  CamNavKind(int type);                                // a decoded TYPE's CAMK_ bit, 0 none
bool CamNavHeader(const char* line);                      // the file's first line (not Google's page instead)
int  CamNavRow(const char* line, int kinds, char* out, int cap);   // a source line -> speedcam.txt's (CR LF);
                                                                   // its length, 0: not a wanted camera

// The answer's bytes in any pieces -> the wanted cameras' lines through emit (false: not written, stop).
typedef bool (*CamNavEmit)(void* ctx, const char* s, int n);
enum { CNP_HEADER, CNP_ROWS, CNP_REFUSED };   // the header awaited, the rows, not the cameras file
struct CamNavParse {
    char line[256];
    int  len;
    bool over;     // the line is longer than `line`: skipped
    int  state;    // CNP_
    int  kinds;
    int  cams;     // lines written
};
void CamNavStart(CamNavParse* p, int kinds);
bool CamNavFeed(CamNavParse* p, const char* data, int n, CamNavEmit emit, void* ctx);   // false: refused or stopped
bool CamNavEnd(CamNavParse* p, CamNavEmit emit, void* ctx);   // the last line; true: the file was the cameras'
