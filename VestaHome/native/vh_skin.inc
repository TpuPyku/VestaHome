// vh_skin.inc - part of home.cpp (included there, in order): the skin's glue - where its lines go (the colours, the
// pictures, the fonts, the icons: SkinTarget), its icons loaded, and its export. Reading the files: skin.cpp.

// ---------------------------------------------------------------- skin

static const SkinColorKey kSkinColors[] = {
    { L"ink",     &kInk,     "background" },
    { L"panel",   &kPanel,   "tiles, buttons, widgets" },
    { L"line",    &kLine,    "borders" },
    { L"text",    &kText,    "main text, built-in icons" },
    { L"muted",   &kMuted,   "secondary text" },
    { L"dim",     &kDim,     "inactive text" },
    { L"accent",  &kOrange,  "pressed button, active mode, headings" },
    { L"facet",   &kFacet,   "tile corner" },
    { L"mosaic1", &kTri[0],  "built-in background triangles (unused with a background picture)" },
    { L"mosaic2", &kTri[1],  "" },
    { L"mosaic3", &kTri[2],  "" },
    { L"mosaic4", &kTri[3],  "" },
    { L"panel2",  &kPanel2,  "pills, buttons, nested cards" },
    { L"off",     &kOff,     "unavailable" },
    { L"ok",      &kOk,      "call" },
    { L"stop",    &kStop,    "hang up, missed call" },
    { L"margin",  &kMargin,  "around a photo" },
};

// PNG icon into premultiplied RGBA. Up to 256 x 256: icons only, keeps memory bounded.
static bool LoadImg(const wchar_t* path, Img* im)
{
    DWORD size;
    char* data = ReadAll(path, &size);
    if (!data)
        return false;
    int comp;
    im->px = stbi_load_from_memory((unsigned char*)data, size, &im->w, &im->h, &comp, 4);
    free(data);
    if (im->px && (im->w > 256 || im->h > 256)) {
        stbi_image_free(im->px);
        im->px = NULL;
    }
    if (!im->px)
        return false;
    for (int i = 0; i < im->w * im->h; i++) {
        unsigned char* p = im->px + i * 4;
        for (int k = 0; k < 3; k++)
            p[k] = (unsigned char)(p[k] * p[3] / 255);
    }
    return true;
}

// The skin (skin.cpp) into the shell's colours, pictures, fonts and icons. Read once at start (before the fonts and
// the pictures are loaded: the icons' files are kept, loaded at their first use).
static void LoadSkin()
{
    SkinTarget t;
    memset(&t, 0, sizeof(t));
    t.colors = kSkinColors;
    t.nColors = (int)(sizeof(kSkinColors) / sizeof(kSkinColors[0]));
    t.pic[SKP_BACKGROUND] = s_skinBg;
    t.pic[SKP_SAVER] = s_skinSaver;
    t.pic[SKP_TILE] = s_skinTile;
    t.pic[SKP_CARD] = s_skinCard[0];
    t.pic[SKP_CARD_SMALL] = s_skinCard[1];
    t.pic[SKP_BACKGROUND_ALL] = s_skinBgAll;
    t.iconKey = kIconKey;
    t.iconPath = s_iconPath;
    t.nIcons = IC_COUNT;
    t.face = s_userFace;
    t.font = s_userFont;
    wchar_t udirs[kContentDirs][MAX_PATH];
    int nd = VhContentDirs(L"Skin", udirs);
    SkinThemeChosen(s_dir, s_themeLoaded);
    SkinLoad(&t, s_dir, s_themeLoaded, udirs, nd);
    s_userAccent = t.userAccent;
    s_userFacet = t.userFacet;
}

static void ThemesFind(ThemeList* l)   // (the page "Тема")
{
    wchar_t udirs[kContentDirs][MAX_PATH];
    SkinThemesFind(l, udirs, VhContentDirs(L"Skin", udirs));
}

#ifndef UNDER_CE
// ---------------------------------------------------------------- skin export (PC: VestaHomePC.exe /export)

// Writes the built-in icons to Skin\ as <name>.png (64 x 64, drawn 4x larger white on black and averaged
// into the alpha channel: antialiased lines) and skin.ini with the built-in colours. No pressed variants and
// no background picture: they cost memory on the unit (the pressed state tints the icon dark, the background
// is the built-in mosaic). Doesn't read the existing skin.ini.
static void ExportSkin()
{
    wchar_t dir[MAX_PATH], path[MAX_PATH];
    _snwprintf(dir, MAX_PATH, L"%sSkin\\", s_dir);
    CreateDirectory(dir, NULL);

    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = 800;
    bi.bmiHeader.biHeight = -480;   // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = NULL;
    HBITMAP bmp = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    HDC dc = CreateCompatibleDC(NULL);
    HGDIOBJ ob = SelectObject(dc, bmp);
    const unsigned* px = (const unsigned*)bits;   // 0x00RRGGBB

    static unsigned char out[64 * 64 * 4];
    for (int ic = 0; ic < IC_COUNT; ic++) {
        if (!kIconKey[ic])
            continue;
        Fill(dc, 0, 0, 256, 256, RGB(0, 0, 0));
        PaintIcon(dc, (Icon)ic, 0, 0, 256, RGB(255, 255, 255));
        GdiFlush();
        for (int y = 0; y < 64; y++)
            for (int x = 0; x < 64; x++) {
                int sum = 0;
                for (int j = 0; j < 4; j++)
                    for (int i = 0; i < 4; i++)
                        sum += (px[(y * 4 + j) * 800 + x * 4 + i] >> 16) & 255;
                unsigned char* o = out + (y * 64 + x) * 4;
                o[0] = GetRValue(kText);
                o[1] = GetGValue(kText);
                o[2] = GetBValue(kText);
                o[3] = (unsigned char)(sum / 16);
            }
        _snwprintf(path, MAX_PATH, L"%s%s.png", dir, kIconKey[ic]);
        WritePng(path, out, 64, 64, 4);
    }
    SelectObject(dc, ob);
    DeleteDC(dc);
    DeleteObject(bmp);

    _snwprintf(path, MAX_PATH, L"%sskin.ini", dir);
    FILE* f = _wfopen(path, L"w");
    if (!f)
        return;
    fprintf(f, "; VestaHome skin: the Skin folder next to VestaHome.exe. Read once at start.\n"
               "; [colors]: RRGGBB. [images]: PNG files in this folder, transparency supported.\n"
               "; Icons are square and drawn scaled: 60 px on tiles, 40 px on buttons, other sizes on the\n"
               "; other screens, where they are tinted with that screen's colour unless it is the text colour.\n"
               "; Optional: <name>_down = a separate pressed picture (otherwise the icon is tinted dark),\n"
               ";   background = an 800 x 480 picture for the main menu instead of the built-in mosaic,\n"
               ";   saver = the screen saver's 800 x 480 picture (kept only while it shows),\n"
               ";   tile = a picture (PNG or JPG, 8..400 px a side) repeated over the background of every\n"
               ";   screen instead of the built-in triangles (the main menu too, unless background is given).\n"
               ";   background_all = an 800 x 480 picture for every screen instead of tile, whole (the main menu\n"
               ";   too, unless background is given; the tile is then not loaded).\n"
               "; Each picture costs memory: a 64 x 64 icon 16 KB, the background 750 KB.\n"
               "; A missing line or file falls back to the built-in drawing.\n\n[colors]\n");
    for (int k = 0; k < (int)(sizeof(kSkinColors) / sizeof(kSkinColors[0])); k++) {
        COLORREF c = *kSkinColors[k].c;
        fprintf(f, "%-8S= %02X%02X%02X%s%s\n", kSkinColors[k].key, GetRValue(c), GetGValue(c), GetBValue(c),
                kSkinColors[k].note[0] ? "   ; " : "", kSkinColors[k].note);
    }
    fprintf(f, "\n[images]\n");
    for (int ic = 0; ic < IC_COUNT; ic++)
        if (kIconKey[ic])
            fprintf(f, "%S = %S.png\n", kIconKey[ic], kIconKey[ic]);
    fclose(f);
}
#endif
