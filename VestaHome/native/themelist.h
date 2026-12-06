// themelist.h - the themes (the user 2026-12-05: several, side by side, a folder each in VHContent\Skin, switched in
// "Тема"): their names, the standard ("") first, the others sorted (any case), each once. Pure, header-only
// (test_themelist).
#ifndef THEMELIST_H
#define THEMELIST_H

#include <wchar.h>
#include <string.h>

enum { kThemeMax = 16, kThemeName = 64 };

struct ThemeList {
    int     n;
    wchar_t name[kThemeMax][kThemeName];   // [0] "" - the standard
};

static void ThemeListClear(ThemeList* l)
{
    l->n = 1;
    l->name[0][0] = 0;
}

static int ThemeListFind(const ThemeList* l, const wchar_t* name)   // its place; not there - 0 (the standard)
{
    for (int i = 1; i < l->n; i++)
        if (!_wcsicmp(l->name[i], name))
            return i;
    return 0;
}

static void ThemeListAdd(ThemeList* l, const wchar_t* name)
{
    int len = (int)wcslen(name);
    if (!len || len >= kThemeName || !wcscmp(name, L".") || !wcscmp(name, L"..") || l->n >= kThemeMax
        || ThemeListFind(l, name))
        return;
    int at = 1;
    while (at < l->n && _wcsicmp(l->name[at], name) < 0)
        at++;
    memmove(l->name[at + 1], l->name[at], (l->n - at) * sizeof(l->name[0]));
    wcscpy(l->name[at], name);
    l->n++;
}

static int ThemeStep(int cur, int n, int dir)   // the next (dir 1) or the one before (-1), round
{
    return ((cur + dir) % n + n) % n;
}

#endif
