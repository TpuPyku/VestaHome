// test_textdoc.cpp - textdoc.cpp on the PC: reading a text into lines (UTF-8 with or without its BOM, ANSI, CRLF or
// LF, too long, too many lines), key=value, the keyboard's part, a line added / deleted, written back with its .bak
// (test_textdoc.bat). Files: obj\textdoc_t\.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "textdoc.h"

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static TextDoc s_d;

static TdRead Parse(const char* text)   // (TdParse cuts the text in place: a copy)
{
    static char buf[64 * 1024];
    strcpy(buf, text);
    return TdParse(&s_d, buf);
}

static bool Line(int i, const wchar_t* s)
{
    return i < s_d.count && !wcscmp(s_d.line[i], s);
}

static void TestParse()
{
    Check(Parse("a=1\r\n# c\r\n\r\nplain") == TD_OK, "a small file: read whole");
    Check(s_d.count == 4 && Line(0, L"a=1") && Line(1, L"# c") && Line(2, L"") && Line(3, L"plain"),
          "its lines, CR dropped, the last without its end");
    Check(!s_d.bom && !s_d.ansi && !s_d.ro, "plain ASCII: UTF-8, no BOM, writable");
    Parse("x\ny\n");
    Check(s_d.count == 2 && Line(0, L"x") && Line(1, L"y"), "LF ends; no empty line after the last end");
    Parse("\xEF\xBB\xBFk=\xD0\xB4\xD0\xB0\r\n");
    Check(s_d.bom && !s_d.ansi && Line(0, L"k=\x0434\x0430"), "UTF-8 with its BOM: kept, the BOM not a character");
    Parse("\xEF\xBB\xBF");
    Check(s_d.bom && s_d.count == 0, "only a BOM: no lines");
    Parse("k=\xE4\xE0\r\n");
    Check(s_d.ansi && !s_d.bom && s_d.count == 1, "not UTF-8: the ANSI page");
    Parse("");
    Check(s_d.count == 0 && !s_d.ro, "empty: no lines");
    Parse("\xEF\xE0\r\n");
    Check(!s_d.bom && s_d.ansi, "0xEF first, no BOM after it: ANSI, no BOM");
    Parse("x\xBB\xBF\r\n");
    Check(!s_d.bom && s_d.ansi, "the BOM's last two bytes alone: no BOM");
}

static void TestLong()
{
    static char text[kTdMax * 8 + 64];
    char* p = text;
    for (int i = 0; i < kTdMax + 1; i++)
        p += sprintf(p, "l%d\n", i);
    Check(Parse(text) == TD_LONG && s_d.count == kTdMax && s_d.ro, "more than 500 lines: 500, read only");
    text[0] = 0;
    p = text;
    for (int i = 0; i < kTdMax; i++)
        p += sprintf(p, "l%d\n", i);
    Check(Parse(text) == TD_OK && s_d.count == kTdMax && !s_d.ro, "exactly 500 lines (the last ended): whole");
    static char longLine[kTdLen + 16];
    memset(longLine, 'a', kTdLen + 4);
    longLine[kTdLen + 4] = 0;
    strcat(longLine, "\nb");
    Check(Parse(longLine) == TD_CUT && s_d.ro && s_d.count == 2, "a line too long: cut, read only, the rest read");
    Check(wcslen(s_d.line[0]) == kTdLen / 2 && Line(1, L"b"), "the cut line: its first half");
    memset(longLine, 'a', kTdLen - 1);
    longLine[kTdLen - 1] = 0;
    Check(Parse(longLine) == TD_OK && wcslen(s_d.line[0]) == kTdLen - 1, "399 characters: whole");
}

static void TestKeys()
{
    Check(TdKeyLen(L"key=v") == 3 && TdKeyLen(L"k=") == 1, "key=value: the key's length");
    Check(!TdKeyLen(L"=v") && !TdKeyLen(L"plain") && !TdKeyLen(L""), "no key: 0");
    Check(!TdKeyLen(L"#a=b") && !TdKeyLen(L";a=b") && !TdKeyLen(L"[a=b]"), "a comment or a section: no key");
    Parse("name=Test\nplain\n");
    wchar_t buf[kTdLen];
    TdPart(&s_d, 0, buf, kTdLen);
    Check(!wcscmp(buf, L"Test"), "key=value: the keyboard edits the value");
    TdPart(&s_d, 1, buf, kTdLen);
    Check(!wcscmp(buf, L"plain"), "a plain line: all of it");
    TdPart(&s_d, 0, buf, 3);
    Check(!wcscmp(buf, L"Te"), "the part cut to its room");
    Check(TdPutPart(&s_d, 0, L"Other") && Line(0, L"name=Other"), "the value back: the key kept");
    Check(!TdPutPart(&s_d, 0, L"Other") && Line(0, L"name=Other"), "the same value: unchanged");
    Check(TdPutPart(&s_d, 1, L"new") && Line(1, L"new"), "a plain line replaced");
    Check(TdPutPart(&s_d, 1, L"") && Line(1, L""), "a plain line emptied");
    static wchar_t big[kTdLen];
    for (int i = 0; i < kTdLen - 1; i++)
        big[i] = L'z';
    big[kTdLen - 1] = 0;
    Check(TdPutPart(&s_d, 0, big) && wcslen(s_d.line[0]) == kTdLen - 1 && !wcsncmp(s_d.line[0], L"name=zz", 7),
          "key=value longer than a line: cut to a line");
}

static void TestInsertDelete()
{
    Parse("a\nb\nc\n");
    Check(TdInsert(&s_d, 1, L"x") && s_d.count == 4 && Line(0, L"a") && Line(1, L"x") && Line(2, L"b") && Line(3, L"c"),
          "a line in at 1, the rest one down");
    Check(TdInsert(&s_d, 4, L"end") && s_d.count == 5 && Line(4, L"end"), "a line at the end");
    TdDelete(&s_d, 0);
    Check(s_d.count == 4 && Line(0, L"x") && Line(3, L"end"), "the first deleted, the rest one up");
    TdDelete(&s_d, 3);
    Check(s_d.count == 3 && Line(2, L"c"), "the last deleted");
    static char text[kTdMax * 4 + 8];
    char* p = text;
    for (int i = 0; i < kTdMax; i++)
        p += sprintf(p, "l\n");
    Parse(text);
    Check(!TdInsert(&s_d, 0, L"x") && s_d.count == kTdMax, "full: no line added");
}

static wchar_t s_dir[MAX_PATH], s_file[MAX_PATH], s_bak[MAX_PATH];

static int ReadFile(const wchar_t* path, char* buf, int room)
{
    HANDLE h = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD n = 0;
    if (h != INVALID_HANDLE_VALUE) {
        ::ReadFile(h, buf, room - 1, &n, NULL);
        CloseHandle(h);
    }
    buf[n] = 0;
    return h == INVALID_HANDLE_VALUE ? -1 : (int)n;
}

static void WriteText(const wchar_t* path, const char* s)
{
    HANDLE h = CreateFile(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD w;
    WriteFile(h, s, (DWORD)strlen(s), &w, NULL);
    CloseHandle(h);
}

static bool FileIs(const wchar_t* path, const char* s)
{
    static char buf[8192];
    return ReadFile(path, buf, sizeof(buf)) == (int)strlen(s) && !strcmp(buf, s);
}

static void TestSave()
{
    GetCurrentDirectory(MAX_PATH, s_dir);
    wcscat(s_dir, L"\\obj\\textdoc_t");
    CreateDirectory(s_dir, NULL);
    _snwprintf(s_file, MAX_PATH, L"%s\\t.ini", s_dir);
    _snwprintf(s_bak, MAX_PATH, L"%s\\t.ini.bak", s_dir);
    SetFileAttributes(s_file, FILE_ATTRIBUTE_NORMAL);   // (a mutant may have left them read only)
    SetFileAttributes(s_bak, FILE_ATTRIBUTE_NORMAL);
    DeleteFile(s_bak);
    WriteText(s_file, "old\n");
    Parse("\xEF\xBB\xBFk=\xD0\xB4\nx\n");
    TdInsert(&s_d, 2, L"n=1");
    Check(TdSave(&s_d, s_file), "written");
    Check(FileIs(s_file, "\xEF\xBB\xBFk=\xD0\xB4\r\nx\r\nn=1\r\n"), "its BOM kept, UTF-8, CRLF");
    Check(FileIs(s_bak, "old\n"), "the old file as .bak");
    Parse("k=\xE4\xE0\n");
    Check(TdSave(&s_d, s_file) && FileIs(s_file, "k=\xE4\xE0\r\n"), "ANSI written back as ANSI, no BOM");
    Check(FileIs(s_bak, "\xEF\xBB\xBFk=\xD0\xB4\r\nx\r\nn=1\r\n"), "the .bak: the file before, the older one gone");
    Parse("");
    Check(TdSave(&s_d, s_file) && FileIs(s_file, ""), "no lines: an empty file");
    Parse("a\n");
    s_d.ro = true;
    Check(!TdSave(&s_d, s_file) && FileIs(s_file, ""), "read only: never written, the file untouched");
    wchar_t bad[MAX_PATH];
    _snwprintf(bad, MAX_PATH, L"%s\\no such folder\\t.ini", s_dir);
    s_d.ro = false;
    Check(!TdSave(&s_d, bad), "a folder not there: not written");
    TdFree(&s_d);
    Check(s_d.count == 0 && !s_d.bom && !s_d.ansi && !s_d.ro, "freed: nothing, UTF-8 without a BOM");
}

int main()
{
    TestParse();
    TestLong();
    TestKeys();
    TestInsertDelete();
    TestSave();
    printf("test_textdoc: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
