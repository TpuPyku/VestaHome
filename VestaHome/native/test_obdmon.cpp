// test_obdmon.cpp - listening to one CAN ID through the ELM327 (obdmon.cpp) on the PC (test_obdmon.bat).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "obdmon.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static bool Bytes(const ObdFrame& f, const char* want)   // "12 34" against the frame's bytes
{
    char s[64];
    ObdFrame g = f;
    g.id = 0;
    ObdFrameText(&g, 0, s, sizeof(s));
    return !strcmp(s + 3 + (f.n ? 1 : 0), want);
}

static void Frames()
{
    ObdFrame f;
    Check(ObdMonLine("5D7 12 34 56 78 9A BC DE F0", &f) == OML_FRAME, "frame: with spaces");
    Check(f.id == 0x5D7 && f.n == 8 && Bytes(f, "12 34 56 78 9A BC DE F0"), "frame: its ID and 8 bytes");
    Check(ObdMonLine("5D7123456789ABCDEF0", &f) == OML_FRAME && f.id == 0x5D7 && f.n == 8, "frame: no spaces (ATS0)");
    Check(Bytes(f, "12 34 56 78 9A BC DE F0"), "frame: no spaces - the bytes");
    Check(ObdMonLine("12 34 56", &f) == OML_FRAME && f.id == -1 && f.n == 3, "frame: no header (ATH0)");
    Check(ObdMonLine("123456", &f) == OML_FRAME && f.id == -1 && f.n == 3, "frame: no header, no spaces");
    Check(ObdMonLine("0C6 7F", &f) == OML_FRAME && f.id == 0x0C6 && f.n == 1 && f.b[0] == 0x7F, "frame: short");
    Check(ObdMonLine("350", &f) == OML_FRAME && f.id == 0x350 && f.n == 0, "frame: no data bytes");
    Check(ObdMonLine("> 5da 01 ff", &f) == OML_FRAME && f.id == 0x5DA && f.b[1] == 0xFF, "frame: the prompt, lower case");
    Check(ObdMonLine("  4F8 00 ", &f) == OML_FRAME && f.id == 0x4F8 && f.n == 1, "frame: spaces around");
    Check(ObdMonLine("0C67F", &f) == OML_FRAME && f.id == 0x0C6 && f.n == 1, "frame: short, no spaces");
}

static void Junk()
{
    ObdFrame f;
    Check(ObdMonLine("", &f) == OML_NONE, "junk: empty");
    Check(ObdMonLine(" > ", &f) == OML_NONE, "junk: the prompt alone");
    Check(ObdMonLine("BUFFER FULL", &f) == OML_FULL, "junk: BUFFER FULL");
    Check(ObdMonLine("STOPPED", &f) == OML_STOPPED, "junk: STOPPED");
    Check(ObdMonLine("?", &f) == OML_OTHER, "junk: ?");
    Check(ObdMonLine("OK", &f) == OML_OTHER, "junk: OK");
    Check(ObdMonLine("CAN ERROR", &f) == OML_OTHER, "junk: CAN ERROR");
    Check(ObdMonLine("5D7 12 34 <RX ERROR", &f) == OML_OTHER, "junk: a frame with an error");
    Check(ObdMonLine("5D7 12 34 56 78 9A BC DE F0 11", &f) == OML_OTHER, "junk: 9 bytes");
    Check(ObdMonLine("5D7 1 34", &f) == OML_OTHER, "junk: a byte of one digit");
    Check(ObdMonLine("5D7 123", &f) == OML_OTHER, "junk: a byte of three digits");
    Check(ObdMonLine("5D7 1 34 5", &f) == OML_OTHER, "junk: bytes of one digit, an even count");
    Check(ObdMonLine("1234 56", &f) == OML_OTHER, "junk: a first word of four");
    Check(ObdMonLine("5D7 1234", &f) == OML_OTHER, "junk: a byte of four digits");
    Check(ObdMonLine("5D7 xy", &f) == OML_OTHER, "junk: letters after F");
    Check(ObdMonLine("12", &f) == OML_FRAME && f.id == -1 && f.n == 1, "frame: one byte, no header");
    Check(ObdMonLine("8D7 12", &f) == OML_OTHER, "junk: an ID over 0x7FF");
    Check(ObdMonLine("7FF 12", &f) == OML_FRAME && f.id == 0x7FF, "frame: the last 11-bit ID");
    Check(ObdMonLine("1", &f) == OML_OTHER, "junk: one digit");
    Check(ObdMonLine("5D7123456789ABCDEF011", &f) == OML_OTHER, "junk: 9 bytes, no spaces");
    Check(ObdMonLine("ATMA", &f) == OML_OTHER, "junk: the echo");
    Check(ObdMonLine("123456789012345678901234567890", &f) == OML_OTHER, "junk: too many digits");
}

static void Texts()
{
    ObdFrame f;
    char s[64];
    ObdMonLine("5d7 01 a2", &f);
    ObdFrameText(&f, 0x123, s, sizeof(s));
    Check(!strcmp(s, "5D7 01 A2"), "text: its own ID, upper case");
    ObdMonLine("01 a2", &f);
    ObdFrameText(&f, 0x0C6, s, sizeof(s));
    Check(!strcmp(s, "0C6 01 A2"), "text: no header - the filter's ID");
    ObdMonLine("5D7 12 34 56 78 9A BC DE F0", &f);
    ObdFrameText(&f, 0, s, 12);
    Check(!strcmp(s, "5D7 12 34 5"), "text: cut to its room");
    ObdMonCmd(s, sizeof(s), 0x0C6);
    Check(!strcmp(s, "ATCRA 0C6"), "ATCRA: three digits");
    ObdMonCmd(s, 6, 0x0C6);
    Check(!strcmp(s, "ATCRA"), "ATCRA: cut to its room");
    ObdMonLine("000 01", &f);
    ObdFrameText(&f, 0x5D7, s, sizeof(s));
    Check(!strcmp(s, "000 01"), "text: the ID 000 is its own");
}

static void Hex()
{
    int id = -1;
    Check(ObdMonHex(L"5d7", &id) && id == 0x5D7, "hex: lower case");
    Check(ObdMonHex(L"0x4AC", &id) && id == 0x4AC, "hex: 0x");
    Check(ObdMonHex(L" 7FF ", &id) && id == 0x7FF, "hex: spaces, the last ID");
    Check(ObdMonHex(L"C6", &id) && id == 0xC6, "hex: two digits");
    id = -1;
    Check(!ObdMonHex(L"800", &id) && id == -1, "hex: over 0x7FF");
    Check(!ObdMonHex(L"", &id), "hex: empty");
    Check(!ObdMonHex(L"0x", &id), "hex: 0x alone");
    Check(!ObdMonHex(L"5G7", &id), "hex: not a digit");
    Check(!ObdMonHex(L"1234", &id), "hex: four digits");
    Check(!ObdMonHex(L"12 3", &id), "hex: two words");
    Check(!ObdMonHex(L"\x0414", &id), "hex: a Cyrillic letter");
    Check(ObdMonHex(L"07F", &id) && id == 0x7F, "hex: a leading zero");
    Check(ObdMonHex(L"0X5D7", &id) && id == 0x5D7, "hex: 0X");
    Check(!ObdMonHex(L"5X7", &id), "hex: an X not after a zero");
    Check(!ObdMonHex(L"0007", &id), "hex: four digits, a small value");
    Check(!ObdMonHex(L"00007", &id), "hex: five digits, a small value");
    Check(!ObdMonHex(L"5x7", &id), "hex: x inside");
}

static void Lines()
{
    ObdLines l;
    memset(&l, 0, sizeof(l));
    const char* in = "AB\r\r>C";
    int ends = 0;
    for (const char* p = in; *p; p++)
        if (ObdLinePut(&l, *p)) {
            ends++;
            Check(!strcmp(l.s, "AB"), "lines: the first");
        }
    Check(ends == 1, "lines: empty ones not given");
    Check(ObdLinePut(&l, '\n') && !strcmp(l.s, "C"), "lines: the next after the prompt");
    for (int i = 0; i < 100; i++)
        ObdLinePut(&l, '1');
    Check(ObdLinePut(&l, '\r') && l.over && strlen(l.s) == sizeof(l.s) - 1, "lines: too long - cut, marked");
    Check(!ObdLinePut(&l, '2') && !l.over, "lines: the next one starts afresh");
}

static void Feed()
{
    static ObdMon m;
    ObdMonInit(&m, 0x5D7);
    int r = ObdMonFeed(&m, "5D7 12 34\r5D7 0", 15, 100);
    Check(r == OMF_NEW && m.frames == 1 && !strcmp(m.last, "5D7 12 34"), "feed: a frame");
    r = ObdMonFeed(&m, "1 02\r", 5, 250);
    Check(r == OMF_NEW && m.frames == 2 && !strcmp(m.last, "5D7 01 02"), "feed: a frame across two reads");
    Check(m.recN == (int)strlen("100 5D7 12 34\r\n250 5D7 01 02\r\n") &&
          !memcmp(m.rec, "100 5D7 12 34\r\n250 5D7 01 02\r\n", m.recN), "feed: the recording's lines");
    m.recN = 0;
    r = ObdMonFeed(&m, "BUFFER FULL\r\r>", 14, 300);
    Check(r == (OMF_SAY | OMF_RESTART) && m.fulls == 1, "feed: BUFFER FULL - logged, ATMA again");
    Check(!strcmp(m.say, "ATMA: BUFFER FULL"), "feed: what to log");
    Check(m.recN == 19 && !memcmp(m.rec, "300 # BUFFER FULL\r\n", m.recN), "feed: BUFFER FULL in the recording");
    r = ObdMonFeed(&m, "STOPPED\r>", 9, 310);
    Check(r == (OMF_SAY | OMF_RESTART) && m.fulls == 2, "feed: STOPPED - logged, ATMA again");
    r = ObdMonFeed(&m, "12\r", 3, 320);
    Check(r == OMF_NEW && !strcmp(m.last, "5D7 12"), "feed: no header - the filter's ID");
    m.recN = 0;
    r = ObdMonFeed(&m, "?\r?\r?\r?\r", 8, 400);
    Check(r == OMF_SAY && m.others == 4 && m.frames == 3, "feed: junk logged");
    r = ObdMonFeed(&m, "OK\r", 3, 400);
    Check(r == OMF_SAY && !strcmp(m.say, "ATMA: OK"), "feed: the fifth junk line logged");
    r = ObdMonFeed(&m, "?\r", 2, 400);
    Check(r == 0 && m.others == 6, "feed: junk after five - not logged");
    Check(ObdMonFeed(&m, "\r\n", 2, 400) == 0, "feed: empty lines - nothing");
    static const char lng[] = "1234567890 1234567890 1234567890 1234567890 1234567890 1234567890 1234567890 12345\r";
    m.recN = 0;
    m.others = 0;
    ObdMonFeed(&m, lng, (int)strlen(lng), 4000000000UL);
    Check(m.recN == 11 + 2 + 79 + 2 && !memcmp(m.rec, "4000000000 # 1234567890", 23), "feed: a long junk line whole");
}

static void Full()
{
    static ObdMon m;
    ObdMonInit(&m, 0x0C6);
    m.recN = kObdMonRec - 10;
    ObdMonFeed(&m, "0C6 7F FF\r", 10, 123456);
    Check(m.lost == 1 && m.frames == 1 && m.recN == kObdMonRec - 10, "full: no room - the frame lost, counted");
    m.recN = kObdMonRec - 13;
    ObdMonFeed(&m, "0C6 7F FF\r", 10, 1);
    Check(m.lost == 1 && m.recN == kObdMonRec, "full: room to the last byte");
}

static void Files()
{
    SYSTEMTIME t;
    memset(&t, 0, sizeof(t));
    t.wYear = 2026;
    t.wMonth = 11;
    t.wDay = 29;
    t.wHour = 14;
    t.wMinute = 3;
    t.wSecond = 5;
    wchar_t s[MAX_PATH];
    ObdMonName(s, MAX_PATH, 0x0C6, &t);
    Check(!wcscmp(s, L"obd_0C6_261129_140305.txt"), "file: its name");
    ObdMonMarkPath(s, MAX_PATH, L"\\SDMemory\\VestaLogs\\obd_0C6_261129_140305.txt");
    Check(!wcscmp(s, L"\\SDMemory\\VestaLogs\\obd_0C6_261129_140305_marks.txt"), "file: the marks beside it");
    ObdMonMarkPath(s, MAX_PATH, L"x");
    Check(!wcscmp(s, L"x_marks.txt"), "file: the marks of a name without .txt");
    ObdMonMarkPath(s, MAX_PATH, L"abcd");
    Check(!wcscmp(s, L"abcd_marks.txt"), "file: four letters, no .txt");
    ObdMonMarkPath(s, MAX_PATH, L".TXT");
    Check(!wcscmp(s, L"_marks.txt"), "file: .txt alone");
    ObdMonMarkPath(s, 8, L"obd.txt");
    Check(!wcscmp(s, L"obd_mar"), "file: the marks' path cut to its room");
    ObdMonName(s, 9, 0x0C6, &t);
    Check(!wcscmp(s, L"obd_0C6_"), "file: the name cut to its room");
    char m[32];
    ObdMonMarkLine(m, sizeof(m), 12345, OMK_DOOR);
    Check(!strcmp(m, "12345 door\r\n"), "mark: door");
    ObdMonMarkLine(m, sizeof(m), 0, OMK_DRIVE);
    Check(!strcmp(m, "0 drive\r\n"), "mark: drive");
    ObdMonMarkLine(m, 5, 12345, OMK_DOOR);
    Check(!strcmp(m, "1234"), "mark: cut to its room");
    Check(!wcscmp(ObdMonMarkName(OMK_HANDBRAKE), L"\x0420\x0443\x0447\x043D\x0438\x043A"), "mark: its button");
    const int* ids = ObdMonIds();
    Check(ids[0] == 0x0C6 && ids[6] == 0x5D7 && ids[kObdMonIds - 1] == 0x6FB, "the IDs offered");
}

int main()
{
    Frames();
    Junk();
    Texts();
    Hex();
    Lines();
    Feed();
    Full();
    Files();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
