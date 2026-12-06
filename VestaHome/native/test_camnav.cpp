// test_camnav.cpp - the openSpeedcam camera base as VestaHome downloads it (camnav.cpp), on the PC. The cases mirror
// OSMapsCE offline/speedcams.py and its offline/test/test_speedcams.py (parse, camera, download's CSV check).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "camnav.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static char s_out[4096];
static int  s_outLen;
static bool s_emitOk = true;

static bool Collect(void*, const char* s, int n)
{
    if (s_outLen + n < (int)sizeof(s_out)) {
        memcpy(s_out + s_outLen, s, n);
        s_outLen += n;
        s_out[s_outLen] = 0;
    }
    return s_emitOk;
}

// The whole text through the parser in pieces of `step` bytes: the lines written; false when refused.
static bool Run(const char* text, int kinds, int step)
{
    s_outLen = 0;
    s_out[0] = 0;
    CamNavParse p;
    CamNavStart(&p, kinds);
    int n = (int)strlen(text);
    for (int i = 0; i < n; i += step)
        if (!CamNavFeed(&p, text + i, n - i < step ? n - i : step, Collect, NULL))
            return false;
    return CamNavEnd(&p, Collect, NULL);
}

static bool Row(const char* line, int kinds, const char* want)
{
    char out[128];
    int n = CamNavRow(line, kinds, out, sizeof(out));
    return want ? n == (int)strlen(want) && !strcmp(out, want) : n == 0;
}

static bool Cam(int kind, int speed, int type, int limit)
{
    int t = -1, l = -1;
    return CamNavCamera(kind, speed, &t, &l) && t == type && l == limit;
}

static bool NotCam(int kind, int speed)
{
    int t, l;
    return !CamNavCamera(kind, speed, &t, &l);
}

// test_speedcams.py's CSV (cp1251 bytes kept as they are: the parser never decodes text)
static const char kCsv[] =
    "IDX,X,Y,TYPE,SPEED,DirType,Direction\r\n"
    "1,37.6175,55.7558,1,60,1,90\r\n"
    "2,37.5,55.7,101,40,0,0\r\n"
    "\r\n"
    "\xec\xf3\xf1\xee\xf0,\xf1\xf2\xf0\xee\xea\xe0\r\n"
    "3;37.61;55.75;102;0;0;0\r\n"
    "4,37.62,55.76,105,0,0,0\r\n"
    "5,30.3,59.9,3,40,2,180\r\n"
    "6,37.63,55.77,5,0,0,0\r\n"
    "7,37.64,55.78,999,0,0,0\r\n";

static const char kCsvCams[] =
    "1,37.6175,55.7558,1,60,1,90\r\n5,30.3,59.9,3,40,2,180\r\n6,37.63,55.77,5,0,0,0\r\n";

int main()
{
    // speedcams.camera: test_new_navitel_codes (New Navitel's subtype in SPEED)
    Check(Cam(101, 155, 1, 0) && Cam(101, 25, 1, 0), "101: a radar complex, a lane camera - static, no limit");
    Check(NotCam(101, 40) && NotCam(101, 5) && NotCam(101, 15) && NotCam(101, 125) && NotCam(101, 160),
          "101's others dropped (a sign, a post, a town, a railway crossing, video control)");
    Check(Cam(5, 65, 5, 60) && Cam(5, 15, 5, 10) && Cam(5, 115, 5, 110), "an ambush x5: control at x5 - 5");
    Check(Cam(5, 145, 5, 0) && Cam(5, 125, 5, 0), "an ambush's 125..155: no limit");
    Check(Cam(5, 60, 5, 60) && Cam(1, 60, 1, 60) && Cam(4, 70, 4, 70), "a plain limit kept");
    // test_speedcam_fillers
    Check(Cam(3, 5, 3, 0) && Cam(1, 160, 1, 0) && Cam(1, 9, 1, 0), "fillers: no limit");
    Check(Cam(1, 10, 1, 10) && Cam(4, 159, 4, 159) && Cam(3, 60, 3, 60), "the edges of a real limit");
    Check(NotCam(102, 0) && NotCam(100, 0) && NotCam(999, 0) && NotCam(0, 60) && NotCam(2, 60),
          "dangers and unknown kinds: not cameras");

    // the kinds chosen: static (1, 4 and 101's), red-light (3), ambushes (5)
    Check(CamNavKind(1) == CAMK_SPEED && CamNavKind(4) == CAMK_SPEED, "1 and 4: speed cameras");
    Check(CamNavKind(3) == CAMK_LIGHT && CamNavKind(5) == CAMK_AMBUSH, "3 red-light, 5 an ambush");
    Check(CamNavKind(2) == 0 && CamNavKind(102) == 0, "others: none");

    // one line -> the line written (X, Y as the source has them, the decoded TYPE and limit)
    Check(Row("1,37.6175,55.7558,1,60,1,90", CAMK_ALL, "1,37.6175,55.7558,1,60,1,90\r\n"), "a camera line kept");
    Check(Row("0,47.768347,41.461119,101,155,1,112", CAMK_ALL, "0,47.768347,41.461119,1,0,1,112\r\n"),
          "101 + 155 written as a static camera without a limit");
    Check(Row("8;37.6;55.7;5;65;0;0", CAMK_ALL, "8,37.6,55.7,5,60,0,0\r\n"), "';' separated, an ambush decoded");
    Check(Row("9,37.6,55.7,1,60.0,1,90.7", CAMK_ALL, "9,37.6,55.7,1,60,1,90\r\n"), "numbers as int(float(v))");
    Check(Row(" 9 , 37.6 ,55.7,1,60,1,90", CAMK_ALL, "9,37.6,55.7,1,60,1,90\r\n"), "spaces around a field");
    Check(Row("1,37.6175,55.7558,1,60,1,90,7,8", CAMK_ALL, "1,37.6175,55.7558,1,60,1,90\r\n"), "more fields: 7 used");
    Check(Row("2,37.5,55.7,101,40,0,0", CAMK_ALL, NULL), "not a camera: no line");
    Check(Row("1,2,3", CAMK_ALL, NULL) && Row("1,2,3,1,60,1", CAMK_ALL, NULL), "too short");
    Check(Row("x,37.6,55.7,1,60,1,90", CAMK_ALL, NULL) && Row("1,37.6,abc,1,60,1,90", CAMK_ALL, NULL) &&
          Row("1,37.6,55.7,1,,1,90", CAMK_ALL, NULL) && Row("1,37.6x,55.7,1,60,1,90", CAMK_ALL, NULL),
          "a bad number: skipped");
    Check(Row("IDX,X,Y,TYPE,SPEED,DirType,Direction", CAMK_ALL, NULL) && Row("", CAMK_ALL, NULL), "header, blank");
    Check(Row("1,37.6,55.7,1,60,1,90", CAMK_LIGHT | CAMK_AMBUSH, NULL) &&
          Row("1,37.6,55.7,101,155,1,90", CAMK_LIGHT, NULL) &&
          Row("5,30.3,59.9,3,40,2,180", CAMK_SPEED, NULL) && Row("6,37.6,55.7,5,0,0,0", CAMK_SPEED, NULL),
          "kinds not chosen: no line");
    {
        char tiny[16];
        Check(CamNavRow("1,37.6175,55.7558,1,60,1,90", CAMK_ALL, tiny, sizeof(tiny)) == 0, "no room: no line");
    }
    {
        char longRow[300], out[400];
        strcpy(longRow, "1,37.6,55.7,1,60,1,");
        memset(longRow + 19, '9', 260);
        longRow[279] = 0;
        Check(CamNavRow(longRow, CAMK_ALL, out, sizeof(out)) == 0, "a row over 255 chars: not taken");
        memset(longRow + 19, '0', 260);   // "1,37.6,55.7,1,60,1,000...090": its direction 90
        strcpy(longRow + 253, "90");
        Check(strlen(longRow) == 255 && CamNavRow(longRow, CAMK_ALL, out, sizeof(out)) > 0 &&
              !strcmp(out, "1,37.6,55.7,1,60,1,90\r\n"), "a row of 255 chars: taken");
        strcpy(longRow + 253, "090");
        Check(strlen(longRow) == 256 && CamNavRow(longRow, CAMK_ALL, out, sizeof(out)) == 0, "256 chars: not taken");
    }
    {
        char out[40];
        Check(CamNavRow("1,37.6175,55.7558,1,60,1,90", CAMK_ALL, out, 30) == 29, "the line and its end fit: taken");
        Check(CamNavRow("1,37.6175,55.7558,1,60,1,90", CAMK_ALL, out, 29) == 0, "no room for the end: not taken");
    }
    Check(Row("\t9\t,37.6\t,55.7,1,60,1,90", CAMK_ALL, "9,37.6,55.7,1,60,1,90\r\n"), "tabs around a field");
    Check(Row("1a,37.6,55.7,1,60,1,90", CAMK_ALL, NULL) && Row(",37.6,55.7,1,60,1,90", CAMK_ALL, NULL),
          "the index: a whole decimal number");

    // the header: the source's first line (Google's page instead - refused, the old base kept)
    Check(CamNavHeader("IDX,X,Y,TYPE,SPEED,DirType,Direction // \xd1\xe3\xe5\xed NNSpeedCam"), "the source's header");
    Check(CamNavHeader("\xef\xbb\xbfIDX,X,Y") && CamNavHeader("  IDX,"), "a BOM, spaces before it");
    Check(!CamNavHeader("<!DOCTYPE html><html>") && !CamNavHeader("IDX") && !CamNavHeader("1,37.6,55.7,1,60,1,90"),
          "anything else: not the file");

    // the stream: lines over any pieces, only cameras written, the header first
    for (int step = 1; step <= 64; step = step * 2 + 1) {
        Check(Run(kCsv, CAMK_ALL, step) && !strcmp(s_out, kCsvCams), "test_speedcams' CSV: its cameras");
    }
    {
        CamNavParse p;
        CamNavStart(&p, CAMK_ALL);
        CamNavFeed(&p, kCsv, (int)strlen(kCsv), Collect, NULL);
        CamNavEnd(&p, Collect, NULL);
        Check(p.cams == 3, "the cameras counted");
    }
    Check(Run("\r\n\xef\xbb\xbfIDX,X,Y\n1,37.6,55.7,1,60,1,90", CAMK_ALL, 5) &&
          !strcmp(s_out, "1,37.6,55.7,1,60,1,90\r\n"), "blank lines before the header; the last line unended");
    Check(Run("IDX,X,Y\n1,37.6,55.7,1,60,1,90\n", CAMK_LIGHT, 7) && !s_out[0], "none of the kinds: true, nothing");
    Check(!Run("<html><head><title>Google Drive - Virus scan warning</title>\n1,37.6,55.7,1,60,1,90\n", CAMK_ALL, 9) &&
          !s_out[0], "Google's page: refused, nothing written");
    Check(!Run("", CAMK_ALL, 1) && !Run("\r\n\r\n", CAMK_ALL, 1), "an empty answer: no header, refused");
    Check(Run("   \nIDX,X\n1,37.6,55.7,1,60,1,90\n", CAMK_ALL, 64) && !strcmp(s_out, "1,37.6,55.7,1,60,1,90\r\n"),
          "a line of spaces before the header: blank");
    {
        CamNavParse p;
        CamNavStart(&p, CAMK_ALL);
        bool first = CamNavFeed(&p, "<html>\n", 7, Collect, NULL);
        Check(!first && !CamNavFeed(&p, "IDX,X\n1,37.6,55.7,1,60,1,90\n", 28, Collect, NULL) &&
              !CamNavEnd(&p, Collect, NULL), "refused once: refused for good");
    }
    {
        char longLine[600];
        memset(longLine, '1', sizeof(longLine));
        strcpy(longLine, "IDX,X,Y\n1,37.6,55.7,1,60,1,90");
        memset(longLine + 29, '0', 400);   // a line of 429 chars: cut, so skipped
        strcpy(longLine + 429, "\n2,37.6,55.7,1,70,1,90\n");
        Check(Run(longLine, CAMK_ALL, 13) && !strcmp(s_out, "2,37.6,55.7,1,70,1,90\r\n"), "an overlong line skipped");
        strcpy(longLine, "IDX,X\n1,37.6,55.7,1,60,1,");   // a row of 255 chars: taken; of 256: skipped
        memset(longLine + 25, '0', 236);   // (19 + 236)
        strcpy(longLine + 261, "\n");
        Check(Run(longLine, CAMK_ALL, 64) && !strcmp(s_out, "1,37.6,55.7,1,60,1,0\r\n"), "a 255-char row in the stream");
        memset(longLine + 25, '0', 237);
        strcpy(longLine + 262, "\n");
        Check(Run(longLine, CAMK_ALL, 64) && !s_out[0], "a 256-char row in the stream: skipped");
    }
    s_emitOk = false;
    Check(!Run("IDX,X\n1,37.6,55.7,1,60,1,90\n2,1,1,1,1,1,1\n", CAMK_ALL, 64), "the file not written: stopped");
    Check(!Run("IDX,X\n1,37.6,55.7,1,60,1,90", CAMK_ALL, 64), "the last line not written: stopped");
    s_emitOk = true;

    // the countries: the settings' list, their files
    Check(CamNavMask(L"RU") == 1 << CN_RU && CamNavMask(L"RU,BY,UA,KZ") == (1 << CN_COUNT) - 1, "codes -> mask");
    Check(CamNavMask(L"KZ,XX,,ru") == 1 << CN_KZ && CamNavMask(L"") == 0 && CamNavMask(L"RUS") == 0,
          "unknown codes ignored");
    {
        wchar_t s[32];
        CamNavList(1 << CN_UA | 1 << CN_RU, s, 32);
        Check(!wcscmp(s, L"RU,UA"), "mask -> codes in order");
        CamNavList(0, s, 32);
        Check(!s[0], "none: empty");
        CamNavList((1 << CN_COUNT) - 1, s, 6);
        Check(!wcscmp(s, L"RU,BY"), "no room: as many whole codes as fit");
        CamNavList((1 << CN_COUNT) - 1, s, 5);
        Check(!wcscmp(s, L"RU"), "no room for the end: the code left out");
        CamNavList(~0, s, 32);
        Check(!wcscmp(s, L"RU,BY,UA,KZ"), "bits beyond the countries: none");
        CamNavNames(1 << CN_KZ | 1 << CN_BY, s, 32);
        Check(!wcscmp(s, L"\x0411\x0435\x043b\x0430\x0440\x0443\x0441\x044c, "
                         L"\x041a\x0430\x0437\x0430\x0445\x0441\x0442\x0430\x043d"), "the names for the screen");
        CamNavNames((1 << CN_COUNT) - 1, s, 10);
        Check(!wcscmp(s, L"\x0420\x043e\x0441\x0441\x0438\x044f"), "names: no room, whole names only");
    }
    {
        char url[160];
        CamNavUrl(CN_RU, url, sizeof(url));
        Check(!strcmp(url, "https://drive.google.com/uc?export=download&id=1h1H9k4t4mbnKy1WKs5Y9VBApGuW6qwFV"),
              "Russia's file");
        CamNavUrl(CN_KZ, url, sizeof(url));
        Check(!strcmp(url, "https://drive.google.com/uc?export=download&id=1dJRH4uyQ2vNtpPPXqcaMOp5nyhs0rYvN"),
              "Kazakhstan's file");
        CamNavUrl(CN_BY, url, sizeof(url));
        Check(strstr(url, "1FauoFsG535LdzRbEHTnVBO6yjEh53KB5") != NULL, "Belarus's file");
        CamNavUrl(CN_UA, url, sizeof(url));
        Check(strstr(url, "1mpV3eOKR4JTtxOiEbPZMzixV4kNl6y-W") != NULL, "Ukraine's file");
        memset(url, 'x', sizeof(url));
        CamNavUrl(CN_RU, url, 20);
        Check(!strcmp(url, "https://drive.googl"), "no room: cut, ended");
    }
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
