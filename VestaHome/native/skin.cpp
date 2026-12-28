// skin.cpp - VestaHome's skin read from its files (skin.h).
#include "skin.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "skinline.h"
#include "textfile.h"
#include "vhlog.h"
#include "vtheme.h"   // VestaCore: VThemeName

// Whose skin file: the installer's skin.ini, a theme's user_skin.ini (as the skin, its fonts taken), the user's own.
enum { SKF_BASE, SKF_THEME, SKF_USER };

static const wchar_t* const kPicKey[SKP_COUNT] = { L"background", L"saver", L"tile", L"card", L"card_small",
                                                   L"background_all" };

static void SkinColor(SkinTarget* t, const wchar_t* key, COLORREF c, bool user)
{
    for (int k = 0; k < t->nColors; k++)
        if (!_wcsicmp(key, t->colors[k].key))
            *t->colors[k].c = c;
    if (!_wcsicmp(key, L"accent")) {   // (whose the last one is; a theme's: the loose file's facet is not for it)
        t->userAccent = user;
        t->userFacet = t->userFacet && user;
    }
    if (!_wcsicmp(key, L"facet"))
        t->userFacet = user;
}

static void SkinFont(SkinTarget* t, const wchar_t* key, const wchar_t* val, const wchar_t* file)
{
    if (!_wcsicmp(key, L"face"))
        wcsncpy(t->face, val, 47);
    else if (!_wcsicmp(key, L"regular") || !_wcsicmp(key, L"bold"))
        wcscpy(t->font[!_wcsicmp(key, L"bold")], file);
}

static bool SkinPic(SkinTarget* t, const wchar_t* key, const wchar_t* file)   // a named picture: its file
{
    for (int k = 0; k < SKP_COUNT; k++)
        if (!_wcsicmp(key, kPicKey[k])) {
            wcscpy(t->pic[k], file);
            return true;
        }
    return false;
}

// An icon's picture (<name> or <name>_down): kept by name, loaded at its first use (only the drawn ones)
static void SkinIcon(SkinTarget* t, wchar_t* key, const wchar_t* file)
{
    int len = (int)wcslen(key);
    int down = len > 5 && !_wcsicmp(key + len - 5, L"_down");
    if (down)
        key[len - 5] = 0;
    for (int ic = 0; ic < t->nIcons; ic++)
        if (t->iconKey[ic] && !_wcsicmp(key, t->iconKey[ic])) {
            free(t->iconPath[ic][down]);
            t->iconPath[ic][down] = _wcsdup(file);
        }
}

// One skin file (skin.ini, or user_skin.ini: only its lines, they win; the user's accent / facet noted): [colors]
// name = RRGGBB, [images] name = file in dir, [fonts] face / regular / bold (a theme's or the user's only).
static void SkinFile(SkinTarget* t, const wchar_t* path, const wchar_t* dir, int kind)
{
    DWORD size;
    char* buf = ReadAll(path, &size);
    if (!buf)
        return;
    int section = SKS_COLORS;
    char* p = Utf8Text(buf);
    wchar_t line[300], key[32], val[MAX_PATH];
    COLORREF c;
    while (NextUtf8Line(&p, line, 300)) {
        int what = SkinLine(line, &section, key, 32, val, MAX_PATH - 64, &c);
        if (what == SKL_COLOR)
            SkinColor(t, key, c, kind == SKF_USER);
        if (what != SKL_FILE)
            continue;
        wchar_t file[MAX_PATH];
        _snwprintf(file, MAX_PATH, L"%s%s", dir, val);
        file[MAX_PATH - 1] = 0;
        if (section == SKS_FONTS) {
            if (kind != SKF_BASE)
                SkinFont(t, key, val, file);
        } else if (!SkinPic(t, key, file)) {
            SkinIcon(t, key, file);
        }
    }
    free(buf);
}

// A picture of the skin with the same file name in the user's folder: that one (VHContent\Skin\radio.png over
// Skin\radio.png - the user 2026-11-19).
static void SkinUserFile(wchar_t* path, const wchar_t* udir)
{
    if (!path || !path[0])
        return;
    const wchar_t* name = wcsrchr(path, L'\\');
    wchar_t u[MAX_PATH];
    _snwprintf(u, MAX_PATH, L"%s%s", udir, name ? name + 1 : path);
    u[MAX_PATH - 1] = 0;
    if (GetFileAttributes(u) != 0xFFFFFFFF && wcslen(u) < MAX_PATH)
        wcscpy(path, u);
}

static void SkinUserIcon(wchar_t** path, const wchar_t* udir)   // (an icon's: malloc'ed)
{
    if (!*path || wcslen(*path) >= MAX_PATH - 1)
        return;
    wchar_t q[MAX_PATH];
    wcscpy(q, *path);
    SkinUserFile(q, udir);
    if (wcscmp(q, *path)) {
        free(*path);
        *path = _wcsdup(q);
    }
}

// One folder of skins over what is loaded: its user_skin.ini and the pictures of the same names as the skin's.
static void SkinDir(SkinTarget* t, const wchar_t* dir, int kind)
{
    wchar_t path[MAX_PATH];
    _snwprintf(path, MAX_PATH, L"%suser_skin.ini", dir);
    path[MAX_PATH - 1] = 0;
    if (GetFileAttributes(path) != 0xFFFFFFFF)
        VLog(L"оформление: %s", path);
    SkinFile(t, path, dir, kind);
    for (int k = 0; k < SKP_COUNT; k++)
        SkinUserFile(t->pic[k], dir);
    for (int ic = 0; ic < t->nIcons; ic++)
        for (int d = 0; d < 2; d++)
            SkinUserIcon(&t->iconPath[ic][d], dir);
}

void SkinThemeChosen(const wchar_t* exeDir, wchar_t* theme)
{
    wchar_t path[MAX_PATH];
    _snwprintf(path, MAX_PATH, L"%sVestaHome.ini", exeDir);
    path[MAX_PATH - 1] = 0;
    DWORD size;
    char* ini = ReadAll(path, &size);
    if (!ini || !VThemeName(ini, theme, kThemeName))
        theme[0] = 0;
    free(ini);
}

void SkinLoad(SkinTarget* t, const wchar_t* exeDir, const wchar_t* theme, wchar_t (*dirs)[MAX_PATH], int nd)
{
    wchar_t path[MAX_PATH], dir[MAX_PATH];
    _snwprintf(dir, MAX_PATH, L"%sSkin\\", exeDir);
    _snwprintf(path, MAX_PATH, L"%sskin.ini", dir);
    SkinFile(t, path, dir, SKF_BASE);
    for (int i = nd - 1; i >= 0; i--)
        SkinDir(t, dirs[i], SKF_USER);
    // the theme over the loose files (the user 2026-12-28: an old Blue Mist left in Skin\ kept its accent over Сумерки)
    for (int i = nd - 1; theme[0] && i >= 0; i--) {
        _snwprintf(dir, MAX_PATH, L"%s%s\\", dirs[i], theme);
        dir[MAX_PATH - 1] = 0;
        SkinDir(t, dir, SKF_THEME);
    }
}

static void ThemesIn(ThemeList* l, const wchar_t* dir)   // one content folder's themes
{
    wchar_t pat[MAX_PATH];
    _snwprintf(pat, MAX_PATH, L"%s*", dir);
    pat[MAX_PATH - 1] = 0;
    WIN32_FIND_DATA fd;
    HANDLE h = FindFirstFile(pat, &fd);
    for (BOOL ok = h != INVALID_HANDLE_VALUE; ok; ok = FindNextFile(h, &fd)) {
        _snwprintf(pat, MAX_PATH, L"%s%s\\user_skin.ini", dir, fd.cFileName);
        pat[MAX_PATH - 1] = 0;
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && GetFileAttributes(pat) != 0xFFFFFFFF)
            ThemeListAdd(l, fd.cFileName);
    }
    if (h != INVALID_HANDLE_VALUE)
        FindClose(h);
}

void SkinThemesFind(ThemeList* l, wchar_t (*dirs)[MAX_PATH], int nd)
{
    ThemeListClear(l);
    for (int i = 0; i < nd; i++)
        ThemesIn(l, dirs[i]);
}
