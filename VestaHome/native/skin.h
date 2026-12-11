// skin.h - VestaHome's skin read from its files (skin.cpp; the lines themselves: skinline.h). Skin\skin.ini (the
// installer's), then the chosen theme's folder VHContent\Skin\<theme>\ as the skin (the user 2026-12-05), then
// VHContent\Skin\user_skin.ini on top (the updates never touch it) - each the card's, then the partition's over it -
// with the pictures of the same names. Read once at start, before the fonts and the pictures are loaded: what it
// names goes where the shell says (SkinTarget), the shell loads it.
#pragma once
#include <windows.h>
#include "themelist.h"

enum { SKP_BACKGROUND, SKP_SAVER, SKP_TILE, SKP_CARD, SKP_CARD_SMALL, SKP_BACKGROUND_ALL, SKP_COUNT };   // its pictures

struct SkinColorKey { const wchar_t* key; COLORREF* c; const char* note; };   // [colors] key = RRGGBB: the colour

struct SkinTarget {
    const SkinColorKey* colors;   // [colors]
    int                 nColors;
    wchar_t*            pic[SKP_COUNT];   // [images] background, saver, tile, card, card_small, background_all:
                                          // its file (MAX_PATH)
    const wchar_t* const* iconKey;        // [images] <name>, <name>_down: an icon's name (NULL: not one)
    wchar_t*         (*iconPath)[2];     // its files, malloc'ed (pressed: [1])
    int                 nIcons;
    wchar_t*            face;             // [fonts] face (48 characters), regular / bold: their files (a theme's or
    wchar_t           (*font)[MAX_PATH];  // the user's only)
    bool                userAccent, userFacet;   // out: the user's own user_skin.ini names its accent / facet
};

// The skin into t. exeDir: the exe's folder with its '\' (Skin\skin.ini there); theme: the chosen one ("" the
// standard); dirs: the content folders' Skin\ (the partition's, then the card's).
void SkinLoad(SkinTarget* t, const wchar_t* exeDir, const wchar_t* theme, wchar_t (*dirs)[MAX_PATH], int nd);
// The theme chosen (screen.skin of exeDir's VestaHome.ini, read here: the skin goes before the settings); "" none
void SkinThemeChosen(const wchar_t* exeDir, wchar_t* theme);   // (kThemeName)
// The themes there are (dirs: the partition's, then the card's): the folders there with a user_skin.ini
void SkinThemesFind(ThemeList* l, wchar_t (*dirs)[MAX_PATH], int nd);
