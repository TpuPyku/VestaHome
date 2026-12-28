// test_skin.cpp - skin.cpp and textfile.cpp on the PC (test_skin.bat): the skin's files in a made-up exe folder
// obj\skin_t\ (Skin\skin.ini, two content folders with a theme and the user's user_skin.ini, pictures of the same
// names), what lands where the shell says; the themes found; the theme chosen; a file's lines.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "skin.h"
#include "textfile.h"

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static wchar_t s_exe[MAX_PATH];             // ...\obj\skin_t\ (the exe's folder)
static wchar_t s_dirs[2][MAX_PATH];         // the content folders' Skin\: the partition's, the card's

static void Put(const wchar_t* rel, const char* text)   // a file under s_exe (its folders made)
{
    wchar_t p[MAX_PATH];
    _snwprintf(p, MAX_PATH, L"%s%s", s_exe, rel);
    p[MAX_PATH - 1] = 0;
    for (wchar_t* s = wcschr(p + wcslen(s_exe), L'\\'); s; s = wcschr(s + 1, L'\\')) {
        *s = 0;
        CreateDirectory(p, NULL);
        *s = L'\\';
    }
    HANDLE h = CreateFile(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD w;
    WriteFile(h, text, (DWORD)strlen(text), &w, NULL);
    CloseHandle(h);
}

static void Wipe(const wchar_t* dir)   // a folder and all in it
{
    wchar_t pat[MAX_PATH], p[MAX_PATH];
    _snwprintf(pat, MAX_PATH, L"%s*", dir);
    WIN32_FIND_DATA fd;
    HANDLE h = FindFirstFile(pat, &fd);
    for (BOOL ok = h != INVALID_HANDLE_VALUE; ok; ok = FindNextFile(h, &fd)) {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L".."))
            continue;
        _snwprintf(p, MAX_PATH, L"%s%s", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            wcscat(p, L"\\");
            Wipe(p);
        } else {
            DeleteFile(p);
        }
    }
    if (h != INVALID_HANDLE_VALUE)
        FindClose(h);
    wcscpy(p, dir);
    p[wcslen(p) - 1] = 0;
    RemoveDirectory(p);
}

static bool EndsWith(const wchar_t* s, const wchar_t* tail)
{
    int n = (int)wcslen(s), t = (int)wcslen(tail);
    return n >= t && !_wcsicmp(s + n - t, tail);
}

enum { C_INK, C_ACCENT, C_FACET, C_COUNT };
static COLORREF s_c[C_COUNT];
static const SkinColorKey kColors[C_COUNT] = { { L"ink", &s_c[C_INK], "" }, { L"accent", &s_c[C_ACCENT], "" },
                                               { L"facet", &s_c[C_FACET], "" } };
enum { I_NONE, I_RADIO, I_MAP, I_COUNT };
static const wchar_t* const kIcons[I_COUNT] = { NULL, L"radio", L"map" };
static wchar_t* s_icon[I_COUNT][2];
static wchar_t s_pic[SKP_COUNT][MAX_PATH], s_face[48], s_font[2][MAX_PATH];
static SkinTarget s_t;

static void Target()   // all empty, the colours built-in 1, 2, 3
{
    for (int i = 0; i < I_COUNT; i++)
        for (int d = 0; d < 2; d++) {
            free(s_icon[i][d]);
            s_icon[i][d] = NULL;
        }
    memset(s_pic, 0, sizeof(s_pic));
    memset(s_face, 0, sizeof(s_face));
    memset(s_font, 0, sizeof(s_font));
    for (int i = 0; i < C_COUNT; i++)
        s_c[i] = i + 1;
    memset(&s_t, 0, sizeof(s_t));
    s_t.colors = kColors;
    s_t.nColors = C_COUNT;
    for (int k = 0; k < SKP_COUNT; k++)
        s_t.pic[k] = s_pic[k];
    s_t.iconKey = kIcons;
    s_t.iconPath = s_icon;
    s_t.nIcons = I_COUNT;
    s_t.face = s_face;
    s_t.font = s_font;
}

static void TestBase()
{
    Put(L"Skin\\skin.ini", "\xEF\xBB\xBF[colors]\r\nink = 102030\r\nnone = 405060\r\nfacet = 222222\r\n"
                           "[images]\r\nradio = radio.png\r\n"
                           "map_down = map_d.png\r\nbackground = bg.png\r\ncard_small = cs.png\r\n"
                           "[fonts]\r\nface = Base\r\nregular = base.ttf\r\n");
    Target();
    SkinLoad(&s_t, s_exe, L"", s_dirs, 2);
    Check(s_c[C_INK] == RGB(0x10, 0x20, 0x30) && s_c[C_ACCENT] == 2, "skin.ini: its colour, the others built-in");
    Check(s_icon[I_RADIO][0] && EndsWith(s_icon[I_RADIO][0], L"\\Skin\\radio.png") && !s_icon[I_RADIO][1],
          "an icon: its file in Skin\\");
    Check(s_icon[I_MAP][1] && EndsWith(s_icon[I_MAP][1], L"\\Skin\\map_d.png") && !s_icon[I_MAP][0],
          "<name>_down: the pressed one");
    Check(EndsWith(s_pic[SKP_BACKGROUND], L"\\Skin\\bg.png") && EndsWith(s_pic[SKP_CARD_SMALL], L"\\Skin\\cs.png")
          && !s_pic[SKP_SAVER][0] && !s_pic[SKP_TILE][0] && !s_pic[SKP_CARD][0] && !s_pic[SKP_BACKGROUND_ALL][0],
          "the named pictures (background is not background_all)");
    Check(!s_face[0] && !s_font[0][0], "skin.ini's fonts: not taken (a theme's or the user's only)");
    Check(!s_t.userAccent && !s_t.userFacet && s_c[C_FACET] == RGB(0x22, 0x22, 0x22),
          "skin.ini's facet: taken, not the user's");
}

static void TestThemeAndUser()
{
    Put(L"VHContent\\Skin\\Dusk\\user_skin.ini", "[colors]\r\naccent = 00FF00\r\n[fonts]\r\nface = Dusk\r\n"
                                                 "bold = dusk_b.ttf\r\n[images]\r\nsaver = s.png\r\n"
                                                 "background_all = all.png\r\n");
    Put(L"VHContent\\Skin\\Dusk\\radio.png", "x");
    Put(L"SDMemory\\VHContent\\Skin\\Dusk\\user_skin.ini", "[colors]\r\naccent = 0000FF\r\n");
    Put(L"VHContent\\Skin\\user_skin.ini", "[colors]\r\nfacet = 111111\r\n");
    Put(L"SDMemory\\VHContent\\Skin\\user_skin.ini", "[colors]\r\nink = 333333\r\n");
    Put(L"SDMemory\\VHContent\\Skin\\bg.png", "x");
    Target();
    SkinLoad(&s_t, s_exe, L"Dusk", s_dirs, 2);
    Check(s_c[C_ACCENT] == RGB(0, 0xFF, 0), "the theme: the partition's over the card's");
    Check(!wcscmp(s_face, L"Dusk") && EndsWith(s_font[1], L"\\Dusk\\dusk_b.ttf") && !s_font[0][0],
          "a theme's fonts taken: face, bold");
    Check(EndsWith(s_pic[SKP_SAVER], L"\\VHContent\\Skin\\Dusk\\s.png"), "a theme's picture");
    Check(EndsWith(s_pic[SKP_BACKGROUND_ALL], L"\\VHContent\\Skin\\Dusk\\all.png") && !s_pic[SKP_TILE][0],
          "background_all: its own picture");
    Check(EndsWith(s_icon[I_RADIO][0], L"\\VHContent\\Skin\\Dusk\\radio.png"),
          "a picture of the same name in the theme's folder: that one");
    Check(EndsWith(s_pic[SKP_BACKGROUND], L"\\SDMemory\\VHContent\\Skin\\bg.png"),
          "the same name in the user's folder: that one");
    Check(EndsWith(s_icon[I_MAP][1], L"\\Skin\\map_d.png") && !wcsstr(s_icon[I_MAP][1], L"VHContent"),
          "none of its name anywhere: the skin's");
    Check(!s_t.userFacet && !s_t.userAccent, "a theme's accent is not the user's, the loose facet not for it");
    Put(L"SDMemory\\VHContent\\Skin\\user_skin.ini", "[colors]\r\naccent = 444444\r\n[fonts]\r\n"
                                                    "face = 0123456789012345678901234567890123456789012345678\r\n"
                                                    "regular = r.ttf\r\n");
    Target();
    SkinLoad(&s_t, s_exe, L"Dusk", s_dirs, 2);
    Check(!s_t.userAccent && !s_t.userFacet && s_c[C_ACCENT] == RGB(0, 0xFF, 0),
          "a theme's accent over the loose file's, the loose facet not kept with it");
    Check(!wcscmp(s_face, L"Dusk"), "a theme's face over the loose file's");
    Check(EndsWith(s_font[0], L"\\SDMemory\\VHContent\\Skin\\r.ttf") && EndsWith(s_font[1], L"\\dusk_b.ttf"),
          "regular: the user's, bold: the theme's");
    Target();
    SkinLoad(&s_t, s_exe, L"", s_dirs, 2);
    Check(s_t.userAccent && s_t.userFacet && s_c[C_ACCENT] == RGB(0x44, 0x44, 0x44) &&
          s_c[C_FACET] == RGB(0x11, 0x11, 0x11), "no theme: the user's own accent and facet noted");
    Check(wcslen(s_face) == 47, "a face's name: 47 characters at most");
    Put(L"SDMemory\\VHContent\\Skin\\user_skin.ini", "[colors]\r\nink = 333333\r\n");
    Put(L"VHContent\\Skin\\user_skin.ini", "[colors]\r\nink = 333333\r\n");
    Target();
    SkinLoad(&s_t, s_exe, L"", s_dirs, 2);
    Check(s_c[C_ACCENT] == 2 && !s_face[0] && !s_pic[SKP_SAVER][0], "no theme: its folder not read");
    Check(!s_t.userAccent && !s_t.userFacet, "the user's other colours: no accent or facet of theirs");
}

static void TestThemes()
{
    ThemeList l;
    Put(L"SDMemory\\VHContent\\Skin\\Alpha\\user_skin.ini", "");
    Put(L"VHContent\\Skin\\Empty\\readme.txt", "");
    SkinThemesFind(&l, s_dirs, 2);
    Check(l.n == 3 && !l.name[0][0] && !wcscmp(l.name[1], L"Alpha") && !wcscmp(l.name[2], L"Dusk"),
          "the themes: the folders with a user_skin.ini, each once, sorted after the standard");
    wchar_t theme[kThemeName] = L"x";
    SkinThemeChosen(s_exe, theme);
    Check(!theme[0], "no VestaHome.ini: no theme");
    Put(L"VestaHome.ini", "a=1\r\nscreen.skin=Dusk\r\n");
    SkinThemeChosen(s_exe, theme);
    Check(!wcscmp(theme, L"Dusk"), "screen.skin: the theme");
    Put(L"VestaHome.ini", "screen.skin=..\r\n");
    SkinThemeChosen(s_exe, theme);
    Check(!theme[0], "not a folder's name: none");
}

static void TestTextFile()
{
    Put(L"lines.txt", "\xEF\xBB\xBF" "a\r\n\xD0\xB4\nlast");
    wchar_t p[MAX_PATH], line[8];
    _snwprintf(p, MAX_PATH, L"%slines.txt", s_exe);
    DWORD size = 0;
    char* buf = ReadAll(p, &size);
    Check(buf && size == 13 && !buf[13], "ReadAll: the bytes and a zero after them");
    char* t = Utf8Text(buf);
    Check(t == buf + 3 && Utf8Text(t) == t, "Utf8Text: past the BOM, none - the same");
    Check(NextUtf8Line(&t, line, 8) && !wcscmp(line, L"a\r"), "a line (its CR is the caller's)");
    Check(NextUtf8Line(&t, line, 8) && !wcscmp(line, L"\x0434"), "UTF-8");
    Check(NextUtf8Line(&t, line, 3) && !line[0], "a line with no room: empty");
    Check(!NextUtf8Line(&t, line, 8), "the end");
    free(buf);
    _snwprintf(p, MAX_PATH, L"%snone.txt", s_exe);
    Check(!ReadAll(p, &size), "no file: NULL");
}

int main()
{
    GetCurrentDirectory(MAX_PATH, s_exe);
    wcscat(s_exe, L"\\obj\\skin_t\\");
    Wipe(s_exe);
    CreateDirectory(s_exe, NULL);
    _snwprintf(s_dirs[0], MAX_PATH, L"%sVHContent\\Skin\\", s_exe);
    _snwprintf(s_dirs[1], MAX_PATH, L"%sSDMemory\\VHContent\\Skin\\", s_exe);
    TestBase();
    TestThemeAndUser();
    TestThemes();
    TestTextFile();
    printf("test_skin: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
