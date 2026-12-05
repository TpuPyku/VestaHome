// vh_skin.inc - part of home.cpp (included there, in order): the skin and its export.

// ---------------------------------------------------------------- skin

struct SkinColor { const wchar_t* key; COLORREF* c; const char* note; };
static const SkinColor kSkinColors[] = {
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

// Whose skin file: the installer's skin.ini, a theme's user_skin.ini (as the skin, its fonts taken), the user's own.
enum { SKF_BASE, SKF_THEME, SKF_USER };

// One skin file (skin.ini, or user_skin.ini: only its lines, they win; the user's accent / facet noted): [colors]
// name = RRGGBB, [images] name = file in dir, [fonts] face / regular / bold (a theme's or the user's only).
static void SkinFile(const wchar_t* path, const wchar_t* dir, int kind)
{
    bool user = kind == SKF_USER, fonts = kind != SKF_BASE;
    DWORD size;
    char* buf = ReadAll(path, &size);
    if (!buf)
        return;
    int section = SKS_COLORS;
    char* p = Utf8Text(buf);
    wchar_t line[300], key[32], val[MAX_PATH];
    COLORREF c;
    while (NextUtf8Line(&p, line, 300)) {
        int kind = SkinLine(line, &section, key, 32, val, MAX_PATH - 64, &c);
        if (kind == SKL_COLOR) {
            for (int k = 0; k < (int)(sizeof(kSkinColors) / sizeof(kSkinColors[0])); k++)
                if (!_wcsicmp(key, kSkinColors[k].key))
                    *kSkinColors[k].c = c;
            s_userAccent = s_userAccent || (user && !_wcsicmp(key, L"accent"));
            s_userFacet = s_userFacet || (user && !_wcsicmp(key, L"facet"));
            continue;
        }
        if (kind != SKL_FILE)
            continue;
        wchar_t file[MAX_PATH];
        _snwprintf(file, MAX_PATH, L"%s%s", dir, val);
        file[MAX_PATH - 1] = 0;
        if (section == SKS_FONTS) {
            if (fonts && !_wcsicmp(key, L"face"))
                wcsncpy(s_userFace, val, 47);
            else if (fonts && (!_wcsicmp(key, L"regular") || !_wcsicmp(key, L"bold")))
                wcscpy(s_userFont[!_wcsicmp(key, L"bold")], file);
            continue;
        }
        wchar_t* named = !_wcsicmp(key, L"background") ? s_skinBg : !_wcsicmp(key, L"saver") ? s_skinSaver
                       : !_wcsicmp(key, L"tile") ? s_skinTile : !_wcsicmp(key, L"card") ? s_skinCard[0]
                       : !_wcsicmp(key, L"card_small") ? s_skinCard[1] : NULL;
        if (named) {
            wcscpy(named, file);
            continue;
        }
        int len = (int)wcslen(key);
        int down = len > 5 && !_wcsicmp(key + len - 5, L"_down");
        if (down)
            key[len - 5] = 0;
        for (int ic = 0; ic < IC_COUNT; ic++)   // kept by name: loaded at its first use (Ico) - only the drawn ones
            if (kIconKey[ic] && !_wcsicmp(key, kIconKey[ic]) && !s_icons[ic][down].px) {
                free(s_iconPath[ic][down]);
                s_iconPath[ic][down] = _wcsdup(file);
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

// One folder of skins over what is loaded: its user_skin.ini and the pictures of the same names as the skin's.
static void SkinDir(const wchar_t* dir, int kind)
{
    wchar_t path[MAX_PATH];
    _snwprintf(path, MAX_PATH, L"%suser_skin.ini", dir);
    path[MAX_PATH - 1] = 0;
    if (GetFileAttributes(path) != 0xFFFFFFFF)
        VLog(L"оформление: %s", path);
    SkinFile(path, dir, kind);
    SkinUserFile(s_skinBg, dir);
    SkinUserFile(s_skinSaver, dir);
    SkinUserFile(s_skinTile, dir);
    SkinUserFile(s_skinCard[0], dir);
    SkinUserFile(s_skinCard[1], dir);
    for (int ic = 0; ic < IC_COUNT; ic++)
        for (int d = 0; d < 2; d++)
            if (s_iconPath[ic][d] && wcslen(s_iconPath[ic][d]) < MAX_PATH - 1) {
                wchar_t q[MAX_PATH];
                wcscpy(q, s_iconPath[ic][d]);
                SkinUserFile(q, dir);
                if (wcscmp(q, s_iconPath[ic][d])) {
                    free(s_iconPath[ic][d]);
                    s_iconPath[ic][d] = _wcsdup(q);
                }
            }
}

// The theme chosen (screen.skin of VestaHome.ini, read here: the skin goes before the settings) into s_themeLoaded.
static void ThemeChosen()
{
    wchar_t path[MAX_PATH];
    _snwprintf(path, MAX_PATH, L"%sVestaHome.ini", s_dir);
    path[MAX_PATH - 1] = 0;
    DWORD size;
    char* ini = ReadAll(path, &size);
    if (!ini || !VThemeName(ini, s_themeLoaded, kThemeName))
        s_themeLoaded[0] = 0;
    free(ini);
}

// Skin\skin.ini (the installer's), then the chosen theme's folder VHContent\Skin\<theme>\ as the skin (the user
// 2026-12-05), then VHContent\Skin\user_skin.ini on top (the updates never touch it) - each the card's, then the
// partition's over it - with the pictures of the same names. Read once at start.
static void LoadSkin()
{
    wchar_t path[MAX_PATH], dir[MAX_PATH], udirs[kContentDirs][MAX_PATH];
    _snwprintf(dir, MAX_PATH, L"%sSkin\\", s_dir);
    _snwprintf(path, MAX_PATH, L"%sskin.ini", dir);
    SkinFile(path, dir, SKF_BASE);
    ThemeChosen();
    int nd = VhContentDirs(L"Skin", udirs);
    for (int i = nd - 1; s_themeLoaded[0] && i >= 0; i--) {
        _snwprintf(dir, MAX_PATH, L"%s%s\\", udirs[i], s_themeLoaded);
        dir[MAX_PATH - 1] = 0;
        SkinDir(dir, SKF_THEME);
    }
    for (int i = nd - 1; i >= 0; i--)
        SkinDir(udirs[i], SKF_USER);
}

// The themes there are (the partition's, then the card's): the folders of VHContent\Skin with a user_skin.ini.
static void ThemesFind(ThemeList* l)
{
    ThemeListClear(l);
    wchar_t udirs[kContentDirs][MAX_PATH], pat[MAX_PATH];
    int nd = VhContentDirs(L"Skin", udirs);
    for (int i = 0; i < nd; i++) {
        _snwprintf(pat, MAX_PATH, L"%s*", udirs[i]);
        pat[MAX_PATH - 1] = 0;
        WIN32_FIND_DATA fd;
        HANDLE h = FindFirstFile(pat, &fd);
        for (BOOL ok = h != INVALID_HANDLE_VALUE; ok; ok = FindNextFile(h, &fd)) {
            _snwprintf(pat, MAX_PATH, L"%s%s\\user_skin.ini", udirs[i], fd.cFileName);
            pat[MAX_PATH - 1] = 0;
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && GetFileAttributes(pat) != 0xFFFFFFFF)
                ThemeListAdd(l, fd.cFileName);
        }
        if (h != INVALID_HANDLE_VALUE)
            FindClose(h);
    }
}

#ifndef UNDER_CE
// ---------------------------------------------------------------- skin export (PC: VestaHomePC.exe /export)

static unsigned long Crc32(unsigned long c, const unsigned char* p, unsigned long n)
{
    c = ~c;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++)
            c = (c >> 1) ^ (0xEDB88320UL & (0 - (c & 1)));
    }
    return ~c;
}

static void PutBE(unsigned char* p, unsigned long v)
{
    p[0] = (unsigned char)(v >> 24);
    p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);
    p[3] = (unsigned char)v;
}

static void PngChunk(FILE* f, const char* type, const unsigned char* data, unsigned long n)
{
    unsigned char b[4];
    PutBE(b, n);
    fwrite(b, 1, 4, f);
    fwrite(type, 1, 4, f);
    fwrite(data, 1, n, f);
    PutBE(b, Crc32(Crc32(0, (const unsigned char*)type, 4), data, n));
    fwrite(b, 1, 4, f);
}

// Minimal PNG writer, 8-bit RGB (ch = 3) or RGBA (ch = 4), deflate "stored" blocks: no compression.
static void WritePng(const wchar_t* path, const unsigned char* px, int w, int h, int ch)
{
    unsigned long line = w * ch + 1, raw = line * h;
    unsigned char* rows = (unsigned char*)malloc(raw);
    unsigned char* z = (unsigned char*)malloc(raw + raw / 65535 * 5 + 16);
    for (int y = 0; y < h; y++) {
        rows[y * line] = 0;   // filter: none
        memcpy(rows + y * line + 1, px + y * w * ch, w * ch);
    }
    unsigned char* q = z;
    *q++ = 0x78;
    *q++ = 0x01;
    for (unsigned long i = 0; i < raw; i += 65535) {
        unsigned long n = raw - i < 65535 ? raw - i : 65535;
        *q++ = i + n == raw ? 1 : 0;
        *q++ = (unsigned char)n;
        *q++ = (unsigned char)(n >> 8);
        *q++ = (unsigned char)~n;
        *q++ = (unsigned char)(~n >> 8);
        memcpy(q, rows + i, n);
        q += n;
    }
    unsigned long a = 1, b = 0;
    for (unsigned long i = 0; i < raw; i++) {
        a = (a + rows[i]) % 65521;
        b = (b + a) % 65521;
    }
    PutBE(q, (b << 16) | a);
    q += 4;
    unsigned char hdr[13];
    PutBE(hdr, w);
    PutBE(hdr + 4, h);
    hdr[8] = 8;
    hdr[9] = ch == 4 ? 6 : 2;
    hdr[10] = hdr[11] = hdr[12] = 0;
    FILE* f = _wfopen(path, L"wb");
    if (f) {
        fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
        PngChunk(f, "IHDR", hdr, 13);
        PngChunk(f, "IDAT", z, (unsigned long)(q - z));
        PngChunk(f, "IEND", NULL, 0);
        fclose(f);
    }
    free(rows);
    free(z);
}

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
