// plugscr.cpp - an add-on's described screen (plugscr.h)
#include <wchar.h>
#include "plugscr.h"

int PlugPageShown(int page, int n, int per)
{
    int last = n > 0 ? (n - 1) / per : 0;
    return page < 0 ? 0 : page > last ? last : page;
}

int PlugPageTurn(int page, int dir, int n, int per)
{
    return PlugPageShown(PlugPageShown(page, n, per) + dir, n, per);
}

bool PlugOwnTap(const wchar_t* type)
{
    return !wcscmp(type, L"button") || !wcscmp(type, L"row") || !wcscmp(type, L"text");
}

bool PlugValueIsText(const wchar_t* type)
{
    return wcscmp(type, L"toggle") && wcscmp(type, L"seg");
}
