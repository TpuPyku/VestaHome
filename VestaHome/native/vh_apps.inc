// vh_apps.inc - part of home.cpp (included there, in order): programs: the list, the editor, the keyboard, their screens.

// ---------------------------------------------------------------- programs (VestaLaunch's, built in)
// The "Apps" screen lists programs from apps.txt next to the exe; shortcuts are added, changed and removed
// right there (own on-screen keyboard and file browser: the unit has neither). The same code as VestaLaunch
// (native/launch.cpp), without its part for the stock shell: no Nav_* events, VestaHome doesn't hide.

enum { F_NAME, F_PATH, F_PARAMS, F_ICON, F_CAMS, F_TEXT };   // fields of the shortcut editor; F_CAMS: the camera file;
                                                             // F_TEXT: a text file for the editor

// Programs of the "Apps" screen, from apps.txt: "Name | \path\to\program.exe | class!title | parameters | icon".
struct App {
    wchar_t name[48];
    wchar_t path[MAX_PATH];
    wchar_t wclass[64];    // optional window to raise, "class!title" like AppLauncher; empty = any window of the process
    wchar_t wtitle[96];
    wchar_t params[200];   // command line passed to the program, may be empty
    wchar_t iconPath[MAX_PATH];   // own icon: .png, .ico or an exe/dll to take it from; relative = from our folder
    HICON   icon;          // the icon from an exe/dll/ico (the program's own if no iconPath), NULL if none
    Img     img;           // the icon from a .png, at most 64 x 64
    bool    exists;
};

// VestaHome is topmost (above the stock shell), so a started program must be raised above it explicitly.
// After the start its window is looked for every 300 ms for up to a minute (VestaCore vappwait.h: which window, when the wait
// ends). The guard: while a raised program
// runs, every window of its process is kept topmost (a dialog it opens is a normal window and would land under
// VestaHome, and the program with it); when it closes, VestaHome is in front again.
enum { TIMER_WAIT = 3, TIMER_GUARD = 4, kGuardMs = 500, kMaxRaised = 16 };
enum { TIMER_LONG = 6, kLongMs = 600 };   // a long press (the keyboard's text field)
// A key held on the keyboard: the bubble of its other characters (VestaCore vkeys), the finger picks one, the release
// types it (the user 2026-11-26). n = 0: none.
enum { kKeyW = 56 };
struct KbBubble { int n, sel, x, y; wchar_t ch[2]; };
static KbBubble s_kbBubble;
static DWORD s_waitPid;
static int   s_waitApp = -1;   // -2: a program not in the list (a widget's tap=), found by s_waitPid
static DWORD s_waitTick;
static Screen s_waitScreen;    // the screen at the start: another one opened meanwhile ends the wait
static HANDLE s_waitProc;      // the started process (has it ended: a launcher), NULL = not known
static bool   s_waitProcOwned;
static AppSnap s_waitSnap;     // the processes with a window at the start (VestaCore vappwait.h)
static HWND  s_raised[kMaxRaised];   // windows we made topmost; dropped again when the program closes
static int   s_raisedCount;
static HANDLE s_guard;        // process of the program in front; NULL = no guard
static DWORD  s_guardPid;
static bool   s_guardOwned;   // s_guard was opened here (otherwise it is s_running's handle, not ours to close)

// Programs started from here: their processes, so that a second tap brings the running copy to the front
// instead of starting another one.
enum { kMaxRunning = 16 };
struct Running { wchar_t path[MAX_PATH]; HANDLE proc; DWORD pid; };
static Running s_running[kMaxRunning];

enum { kMaxApps = 64, kAppsPerPage = 8 };
static App   s_apps[kMaxApps];
static int   s_appCount;
static int   s_page;

// Shortcut editor: works on a copy, written to apps.txt on "Save".
static bool  s_editMode;          // apps screen: a tile opens its editor instead of starting the program
static int   s_editIdx;           // index in s_apps, -1 = new shortcut
static App   s_edit;
static bool  s_delArmed;          // "Delete" was pressed once; the second press deletes

static wchar_t*       s_keysTarget;   // the text being typed: a shortcut's field or a setting
static const wchar_t* s_keysTitle;
static Screen         s_keysBack;     // where "Done" and "Cancel" return to
static bool           s_keysSecret;   // a password: shown as stars, typed at the end only, no copy / paste
static bool           s_keysShown;    // ... its characters shown (the eye, the user 2026-12-07; hidden at each start)
static wchar_t        s_plugText[64]; // an add-on's text field being typed (vh_plugins.inc PlugTextDone)
static void PlugTextDone();
// The text and its cursor (2026-10-22, the user: long lines are edited in the middle) - VestaCore vkeys (moved there
// 2026-10-29, OSMapsCE's search too): typing and backspace work at the cursor; the finger puts and drags it anywhere
// on the field (WndProc: VKeysCursorAt), its handle shows below the line.
enum { kKeyFieldX = 32, kKeyFieldW = 560 };
static VKbd  s_kbd;   // the keyboard: VestaCore vkbd (one for every program) places its keys; its text s_kbd.k
static int   s_keysNum;   // NUM_TEXT: the letters; else the digits' keys of that kind (numpad.h)
static bool    s_clipMenu;     // "Copy" / "Paste" shown in place of the text field

// File browser for the program path: folders and .exe files of s_fdir.
struct FileEnt { wchar_t name[100]; bool dir; };
enum { kMaxFiles = 256, kFilesPerPage = 8 };   // two columns of four rows (kRowStep)
static FileEnt s_files[kMaxFiles];
static int     s_fileCount, s_filePage;
static wchar_t s_fdir[MAX_PATH];  // ends with a backslash
static int     s_filesFor;        // F_PATH: .exe files; F_ICON: pictures (.png, .ico) and .exe/.dll

static bool LoadImg(const wchar_t* path, Img* im);

static int AppsPages()
{
    int tiles = s_appCount + (s_appCount < kMaxApps ? 1 : 0);   // + the "Add" tile
    return (tiles + kAppsPerPage - 1) / kAppsPerPage;
}

static int FilePages()
{
    int pages = (s_fileCount + kFilesPerPage - 1) / kFilesPerPage;
    return pages < 1 ? 1 : pages;
}

// A line too long for maxw shows its end after "…" (paths, typed text). Returns its right edge.
static int TTail(HDC dc, int x, int y, const wchar_t* s, int size, COLORREF c, int weight, int maxw)
{
    if (TextWidth(dc, s, size, weight) <= maxw)
        return T(dc, x, y, s, size, c, weight);
    wchar_t buf[MAX_PATH + 2];
    const wchar_t* p = s;
    do {
        p++;
        _snwprintf(buf, MAX_PATH + 2, L"…%s", p);
        buf[MAX_PATH + 1] = 0;
    } while (*p && TextWidth(dc, buf, size, weight) > maxw);
    return T(dc, x, y, buf, size, c, weight);
}

static bool Exists(const wchar_t* path)
{
    return GetFileAttributes(path) != 0xFFFFFFFF;
}

#define APPS_HEADER \
    "# Programs of the \"Apps\" screen: one per line, \"Name | full path to the exe\".\r\n" \
    "# Lines starting with # are ignored. Save the file as UTF-8.\r\n" \
    "# The started program is raised above the stock shell. If it starts another program (a launcher,\r\n" \
    "# a MortScript), name the window to raise as the third field: \"Name | path | class!title\".\r\n" \
    "# The fourth field is the program's command line: \"Name | path | | parameters\" (third field may be empty).\r\n" \
    "# The fifth field is an own icon: \"Name | path | | | Icons\\name.png\" - a .png (up to 256 x 256), .ico or\r\n" \
    "# an exe/dll to take the icon from; a path without a drive/root is from the launcher's folder.\r\n" \
    "# Shortcuts changed on the \"Apps\" screen rewrite this file; comments other than these are not kept.\r\n"

static const char kDefaultApps[] =
    APPS_HEADER
    "\xD0\xAF\xD0\xBD\xD0\xB4\xD0\xB5\xD0\xBA\xD1\x81 \xD0\xBA\xD0\xB0\xD1\x80\xD1\x82\xD1\x8B | \\SDMMC\\YaMapsCE\\YaMapsCE.exe\r\n"
    "OSM \xD0\xBA\xD0\xB0\xD1\x80\xD1\x82\xD1\x8B | \\SDMMC\\OSMapsCE\\OSMapsCE.exe\r\n"
    "CityGuide | \\SDMMC\\Navi\\CityGuide\\CityGuideCE.exe\r\n";

static void FreeAppIcon(App& a)
{
    ImgCopiesDrop();   // (its scaled copies)

    if (a.icon)
        DestroyIcon(a.icon);
    if (a.img.px)
        free(a.img.px);
    a.icon = NULL;
    a.img.px = NULL;
}

// A shortcut's own icon is kept at most 64 x 64 (the tile's size): averaged down from a bigger picture.
static void ShrinkImg(Img* im)
{
    if (im->w <= 64 && im->h <= 64)
        return;
    int w = im->w > 64 ? 64 : im->w, h = im->h > 64 ? 64 : im->h;
    unsigned char* out = (unsigned char*)malloc(w * h * 4);
    if (!out)
        return;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int x0 = x * im->w / w, x1 = (x + 1) * im->w / w, y0 = y * im->h / h, y1 = (y + 1) * im->h / h;
            int s[4] = { 0, 0, 0, 0 }, n = (x1 - x0) * (y1 - y0);
            for (int sy = y0; sy < y1; sy++)
                for (int sx = x0; sx < x1; sx++)
                    for (int k = 0; k < 4; k++)
                        s[k] += im->px[(sy * im->w + sx) * 4 + k];
            for (int k = 0; k < 4; k++)
                out[(y * w + x) * 4 + k] = (unsigned char)(s[k] / n);
        }
    free(im->px);
    im->px = out;
    im->w = w;
    im->h = h;
}

// The tile's icon: the one chosen for the shortcut (if it loads), otherwise the program's own.
static void LoadAppIcon(App& a)
{
    a.icon = NULL;
    a.img.px = NULL;
    if (a.iconPath[0]) {
        wchar_t file[MAX_PATH];
        if (a.iconPath[0] == L'\\' || wcschr(a.iconPath, L':'))
            wcscpy(file, a.iconPath);
        else
            _snwprintf(file, MAX_PATH, L"%s%s", s_dir, a.iconPath);
        file[MAX_PATH - 1] = 0;
        int n = (int)wcslen(file);
        if (n > 4 && !_wcsicmp(file + n - 4, L".png")) {
            if (LoadImg(file, &a.img)) {
                ShrinkImg(&a.img);
                return;
            }
        } else if (ExtractIconEx(file, 0, &a.icon, NULL, 1) && a.icon) {
            return;
        }
        a.icon = NULL;
    }
    if (a.exists)
        ExtractIconEx(a.path, 0, &a.icon, NULL, 1);
}

// Reads apps.txt (UTF-8, optional BOM); writes an example list on the first start.
static void LoadApps()
{
    for (int i = 0; i < s_appCount; i++)
        FreeAppIcon(s_apps[i]);
    s_appCount = 0;

    wchar_t path[MAX_PATH];
    _snwprintf(path, MAX_PATH, L"%sapps.txt", s_dir);
    DWORD got;
    char* buf = ReadAll(path, &got);
    if (!buf) {
        HANDLE h = CreateFile(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) {
            DWORD w;
            WriteFile(h, kDefaultApps, sizeof(kDefaultApps) - 1, &w, NULL);
            CloseHandle(h);
        }
        buf = ReadAll(path, &got);
        if (!buf)
            return;
    }
    char* p = Utf8Text(buf);
    wchar_t line[400];
    while (s_appCount < kMaxApps && NextUtf8Line(&p, line, 400)) {
        Trim(line);
        wchar_t* bar = wcschr(line, L'|');
        if (!line[0] || line[0] == L'#' || line[0] == L';' || !bar)
            continue;
        *bar = 0;
        App& a = s_apps[s_appCount];
        wcsncpy(a.name, line, 47);
        a.name[47] = 0;
        Trim(a.name);
        // optional third field: window "class!title" (a leading '!' as in AppLauncher profiles is allowed),
        // optional fourth: the program's command line; optional fifth: its own icon
        a.wclass[0] = a.wtitle[0] = a.params[0] = a.iconPath[0] = 0;
        wchar_t* bar2 = wcschr(bar + 1, L'|');
        if (bar2) {
            *bar2 = 0;
            wchar_t* w = bar2 + 1;
            wchar_t* bar3 = wcschr(w, L'|');
            if (bar3) {
                *bar3 = 0;
                wchar_t* bar4 = wcschr(bar3 + 1, L'|');
                if (bar4) {
                    *bar4 = 0;
                    wcsncpy(a.iconPath, bar4 + 1, MAX_PATH - 1);
                    a.iconPath[MAX_PATH - 1] = 0;
                    Trim(a.iconPath);
                }
                wcsncpy(a.params, bar3 + 1, 199);
                a.params[199] = 0;
                Trim(a.params);
            }
            Trim(w);
            if (*w == L'!')
                w++;
            wchar_t* ex = wcschr(w, L'!');
            if (ex) {
                *ex = 0;
                wcsncpy(a.wtitle, ex + 1, 95);
                a.wtitle[95] = 0;
            }
            wcsncpy(a.wclass, w, 63);
            a.wclass[63] = 0;
            Trim(a.wclass);
            Trim(a.wtitle);
        }
        wcsncpy(a.path, bar + 1, MAX_PATH - 1);
        a.path[MAX_PATH - 1] = 0;
        Trim(a.path);
        if (!a.name[0] || !a.path[0])
            continue;
        a.exists = Exists(a.path);
        LoadAppIcon(a);
        s_appCount++;
    }
    free(buf);
}

// Programs on a card that was not up yet at the start (VestaHome starts before the cards, HU 2026-10-27-2):
// looked for again, every 2 s; true = one came (or went).
static bool AppsRecheck()
{
    bool changed = false;
    for (int i = 0; i < s_appCount; i++) {
        App& a = s_apps[i];
        bool e = Exists(a.path);
        if (e != a.exists) {
            a.exists = e;
            FreeAppIcon(a);
            LoadAppIcon(a);
            changed = true;
        }
    }
    return changed;
}

// Writes s_apps back to apps.txt, through a temporary file so a power cut can't leave half a list.
static bool SaveApps()
{
    wchar_t path[MAX_PATH], tmp[MAX_PATH];
    _snwprintf(path, MAX_PATH, L"%sapps.txt", s_dir);
    _snwprintf(tmp, MAX_PATH, L"%sapps.tmp", s_dir);
    HANDLE h = CreateFile(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD w;
    bool ok = WriteFile(h, APPS_HEADER, sizeof(APPS_HEADER) - 1, &w, NULL) != 0;
    for (int i = 0; i < s_appCount && ok; i++) {
        const App& a = s_apps[i];
        wchar_t win[170], line[1000];
        if (a.wtitle[0])
            _snwprintf(win, 170, L"!%s!%s", a.wclass, a.wtitle);
        else
            wcscpy(win, a.wclass);
        if (a.iconPath[0])
            _snwprintf(line, 1000, L"%s | %s | %s | %s | %s\r\n", a.name, a.path, win, a.params, a.iconPath);
        else if (a.params[0])
            _snwprintf(line, 1000, L"%s | %s | %s | %s\r\n", a.name, a.path, win, a.params);
        else if (win[0])
            _snwprintf(line, 1000, L"%s | %s | %s\r\n", a.name, a.path, win);
        else
            _snwprintf(line, 1000, L"%s | %s\r\n", a.name, a.path);
        line[999] = 0;
        char out[3000];
        int n = WideCharToMultiByte(CP_UTF8, 0, line, -1, out, sizeof(out), NULL, NULL);
        ok = n > 1 && WriteFile(h, out, n - 1, &w, NULL);
    }
    CloseHandle(h);
    if (!ok) {
        DeleteFile(tmp);
        return false;
    }
    DeleteFile(path);
    return MoveFile(tmp, path) != 0;
}

static bool Alive(HANDLE proc)
{
    return proc && WaitForSingleObject(proc, 0) == WAIT_TIMEOUT;
}

// The process of a program started from here that still runs, 0 if none. Finished ones are forgotten.
static DWORD RunningPid(const wchar_t* path)
{
    DWORD pid = 0;
    for (int k = 0; k < kMaxRunning; k++) {
        Running& r = s_running[k];
        if (r.proc && !Alive(r.proc)) {
            CloseHandle(r.proc);
            r.proc = NULL;
        }
        if (r.proc && !_wcsicmp(r.path, path))
            pid = r.pid;
    }
    return pid;
}

static void Remember(const wchar_t* path, HANDLE proc, DWORD pid)
{
    int k = 0;
    while (k < kMaxRunning - 1 && s_running[k].proc)
        k++;
    if (s_running[k].proc)   // all slots busy: the last one is forgotten
        CloseHandle(s_running[k].proc);
    wcscpy(s_running[k].path, path);
    s_running[k].proc = proc;
    s_running[k].pid = pid;
}

// A process's handle to wait on: opened here (*owned), else the one it was started with (s_running); NULL if none.
static HANDLE ProcHandle(DWORD pid, bool* owned)
{
#ifdef UNDER_CE
    HANDLE h = OpenProcess(0, FALSE, pid);
#else
    HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, pid);
#endif
    *owned = h != NULL;
    for (int k = 0; !h && k < kMaxRunning; k++)
        if (s_running[k].proc && s_running[k].pid == pid)
            h = s_running[k].proc;
    return h;
}

// An ini file's key set (IniPutSep) and the file written back when that changed: 1 written, 0 already so, -1 not
// read or not written.
static int IniFilePut(const wchar_t* path, const char* key, const char* sep, const char* val)
{
    DWORD n = 0;
    char* in = ReadAll(path, &n);
    char* out = in ? (char*)malloc(n + 64) : NULL;
    bool changed = false;
    int m = out ? IniPutSep(in, (int)n, key, sep, val, out, (int)n + 64, &changed) : -1;
    int r = m < 0 ? -1 : 0;
    if (m > 0 && changed) {
        HANDLE h = CreateFile(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        DWORD put = 0;
        bool ok = h != INVALID_HANDLE_VALUE && WriteFile(h, out, m, &put, NULL) && put == (DWORD)m;
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        r = ok ? 1 : -1;
    }
    free(out);
    free(in);
    return r;
}

// The CAN panel's day/night and clock off - VestaHome keeps them (the user 2026-11-26): the panel sent the MCU its own
// day/night key by the side lights and set the clock at each GPS second in its own zone (Ghidra 26.11, PROJECT.md).
// At its start it reads can_panel.ini, then setting_can.ini (written by its SettingCan.exe; the later wins): both
// set to 0 at each start of ours, the next boot takes it.
static void CanPanelOwnOff()
{
    static const wchar_t* files[2] = { L"\\ResidentFlash\\CAN\\SETTINGS\\can_panel.ini",
                                       L"\\ResidentFlash\\CAN\\SETTINGS\\setting_can.ini" };
    static const char* keys[2] = { "NightMode", "TimeSync" };
    if (!Exists(L"\\ResidentFlash\\CAN\\can_panel.exe"))
        return;
    for (int f = 0; f < 2; f++)
        for (int k = 0; k < 2 && Exists(files[f]); k++) {
            int r = IniFilePut(files[f], keys[k], "=", "0");
            if (r)
                VLog(L"CAN-панель: %S=0 в %s - %s (со следующей загрузки)", keys[k], files[f],
                     r > 0 ? L"записано" : L"не записать");
        }
}

// "CAN-панель при запуске" (Settings -> Car; the user 2026-12-04: on by default): off - the flag CanPanel.off beside
// the panel, read at the boot by our loader in place of can_panel.exe (VestaStub panelstub.h; the installer puts it
// there) - from the next start of the unit. It was on \SDMMC till 2026-12-06 (a user: the panel started, the switch
// back on - the card came up after the loader and VestaHome looked): that one is still written beside it - a loader
// from before reads only it ("Обновить" puts VestaHome alone, not the loader). PC: the flags in the exe's folder, the
// row always shown.
static void CanPanelFlagPath(wchar_t* p, bool old)
{
#ifdef UNDER_CE
    wcscpy(p, old ? L"\\SDMMC\\CanPanel.off" : L"\\ResidentFlash\\CAN\\CanPanel.off");
#else
    _snwprintf(p, MAX_PATH - 1, L"%s%s", s_dir, old ? L"CanPanelOld.off" : L"CanPanel.off");
    p[MAX_PATH - 1] = 0;
#endif
}

static bool CanPanelHere()   // the firmware with the CAN panel
{
#ifdef UNDER_CE
    return Exists(L"\\ResidentFlash\\CAN\\can_panel.exe");
#else
    return true;
#endif
}

static bool CanPanelAutoOn()
{
    wchar_t p[MAX_PATH], old[MAX_PATH];
    CanPanelFlagPath(p, false);
    CanPanelFlagPath(old, true);
    return !Exists(p) && !Exists(old);
}

static bool FlagGone(const wchar_t* p)
{
    return DeleteFile(p) || !Exists(p);
}

// The switch's flag as on says; false - not done (the switch then shows what is there)
static bool CanPanelAutoSet(bool on)
{
    wchar_t p[MAX_PATH], old[MAX_PATH];
    CanPanelFlagPath(p, false);
    CanPanelFlagPath(old, true);
    bool ok = on ? FlagGone(p) && FlagGone(old) : FlagWrite(p);
    if (!on)
        FlagWrite(old);   // (for an older loader; the new one has its own: not a failure)
    VLog(L"CAN-панель при запуске: %s%s", on ? L"загружать" : L"не загружать",
         ok ? L" (со следующего включения ГУ)" : L" - флаг не записан / не удалён");
    return ok;
}

// Navitel sets the system clock from its GPS time (Ghidra 2026-11-05: settings FixupClock, on by default, at most
// each 10 s) and dates that time in its GPSEpoch, 1 by default = 1999-2019: on 05.11.2026 the unit's clock went to
// 22.03.2007 every 10 s while Navitel ran. Its settings get GPSEpoch = 2 (2019-2038) before it starts (it reads
// them then; while it runs they are left alone - it writes its own back at its exit). dir: a folder that may be
// Navitel's (Navitel.exe and Userdata\settings*.ini in it).
static void NavitelEpochIn(const wchar_t* dir)
{
    wchar_t p[MAX_PATH];
    _snwprintf(p, MAX_PATH, L"%s\\Navitel.exe", dir);
    p[MAX_PATH - 1] = 0;
    if (!Exists(p))
        return;
    _snwprintf(p, MAX_PATH, L"%s\\Userdata\\settings*.ini", dir);
    WIN32_FIND_DATA fd;
    HANDLE f = FindFirstFile(p, &fd);
    if (f == INVALID_HANDLE_VALUE)
        return;
    do {
        _snwprintf(p, MAX_PATH, L"%s\\Userdata\\%s", dir, fd.cFileName);
        int r = IniFilePut(p, "GPSEpoch", " = ", "2");
        if (r)
            VLog(L"навител: GPSEpoch = 2 в %s - %s", p, r > 0 ? L"записано" : L"не записать");
    } while (FindNextFile(f, &fd));
    FindClose(f);
}

// The program's folder and that of a path in its arguments (Navitel started by a MortScript of its folder)
static void NavitelEpoch(const App& a)
{
    wchar_t dir[MAX_PATH];
    wcsncpy(dir, a.path, MAX_PATH - 1);
    dir[MAX_PATH - 1] = 0;
    wchar_t* slash = wcsrchr(dir, L'\\');
    if (slash) {
        *slash = 0;
        NavitelEpochIn(dir);
    }
    const wchar_t* q = a.params;
    while (*q == L' ' || *q == L'"')
        q++;
    if (*q != L'\\')
        return;
    wcsncpy(dir, q, MAX_PATH - 1);
    dir[MAX_PATH - 1] = 0;
    wchar_t* e = wcschr(dir, L'"');
    if (e)
        *e = 0;
    slash = wcsrchr(dir, L'\\');
    if (slash) {
        *slash = 0;
        NavitelEpochIn(dir);
    }
}

struct FindApp { HWND found; };
static BOOL CALLBACK EnumApp(HWND h, LPARAM lp);
static bool s_findHidden;   // EnumApp: a hidden window too (a running program that hid itself: GpsSim's "Свернуть")
static void RaiseWindow(HWND h);

static int  NaviApp();       // (vh_tasks.inc: OSMapsCE on the apps' list)
static bool NaviPairGate(int i);   // (vh_plugins.inc: Android Auto's session - asked first)

// The wait for a started program's window (OnWaitTimer): its process, the screen it was started from.
static void WaitStop()
{
    KillTimer(s_wnd, TIMER_WAIT);
    if (s_waitProc && s_waitProcOwned)
        CloseHandle(s_waitProc);
    s_waitProc = NULL;
    s_waitApp = -1;
}

static void WaitStart(int app, DWORD pid)
{
    WaitStop();
    s_waitApp = app;
    s_waitPid = pid;
    s_waitTick = GetTickCount();
    s_waitScreen = s_screen;
    s_waitProc = ProcHandle(pid, &s_waitProcOwned);
    SetTimer(s_wnd, TIMER_WAIT, 300, NULL);
}

static BOOL CALLBACK EnumSnap(HWND h, LPARAM)
{
    DWORD pid = 0;
    if (IsWindowVisible(h) && !GetParent(h) && GetWindowThreadProcessId(h, &pid))
        AppSnapAdd(&s_waitSnap, pid);
    return TRUE;
}

// Before a start: the processes with a window now (a window of another one later is new - a launcher's program).
static void WaitSnap()
{
    AppSnapClear(&s_waitSnap);
    EnumWindows(EnumSnap, 0);
}

static const wchar_t* WaitName()
{
    return s_waitApp >= 0 ? s_apps[s_waitApp].name : L"программа виджета";
}

// Into the log: which window came to the front and why (a user's unit 2026-12-02: Navitel stayed behind VestaHome).
static void AppWinLog(const wchar_t* why, HWND h)
{
    wchar_t cls[48] = L"", title[80] = L"";
    DWORD pid = 0;
    GetClassName(h, cls, 48);
    GetWindowText(h, title, 80);
    GetWindowThreadProcessId(h, &pid);
    VLog(L"приложения: %s - %s: окно %08X «%s» (%s) процесса %08X", WaitName(), why, (unsigned)(UINT_PTR)h, title,
         cls, pid);
}

// A process of the program's exe running (started before VestaHome's restart, or by a launcher), 0 if none.
static DWORD ExePid(const wchar_t* path)
{
    static TaskInfo t;
    TaskSample(&t, s_wnd);
    for (int k = 0; k < t.procCount; k++)
        if (AppExeIs(path, t.proc[k].name))
            return t.proc[k].pid;
    return 0;
}

// The window of s_waitApp / s_waitPid: a visible one, else a hidden one (*hidden).
static HWND FindAppWindow(bool* hidden)
{
    FindApp f = { NULL };
    EnumWindows(EnumApp, (LPARAM)&f);
    *hidden = !f.found;
    s_findHidden = true;
    if (!f.found)
        EnumWindows(EnumApp, (LPARAM)&f);
    s_findHidden = false;
    return f.found;
}

// Already running - started from here, its window "class!title" open, or a process of its exe: its window to the
// front, a hidden one shown again (MUTE twice, its own "Свернуть"; HU sheet 30 p. 18); a process without a window
// yet waited for. false: not running.
static bool RaiseRunning(int i)
{
    const App& a = s_apps[i];
    bool byClass = a.wclass[0] || a.wtitle[0];
    DWORD pid = RunningPid(a.path);
    const wchar_t* how = pid ? L"запущена отсюда" : byClass ? L"по классу!заголовку" : L"по имени exe";
    if (!pid && !byClass)
        pid = ExePid(a.path);
    WaitStop();
    s_waitApp = i;
    s_waitPid = pid;
    bool hidden = false;
    HWND h = pid || byClass ? FindAppWindow(&hidden) : NULL;
    if (!h && !pid) {
        s_waitApp = -1;
        return false;
    }
    if (!h) {
        VLog(L"приложения: %s - уже запущена (%s), процесс %08X без окна - жду его", a.name, how, pid);
        _snwprintf(s_status, 96, L"уже запущена: %s", a.name);
        WaitSnap();
        WaitStart(i, pid);
        return true;
    }
    wchar_t why[64];
    _snwprintf(why, 64, L"уже запущена (%s)%s", how, hidden ? L", скрытое окно показано" : L"");
    why[63] = 0;
    AppWinLog(why, h);
    s_waitApp = -1;
    RaiseWindow(h);
    return true;
}

static void RunApp(int i)
{
    if (i == NaviApp() && NaviPairGate(i))   // (Android Auto's session runs: "close it?" first, the user 2026-12-11)
        return;
    const App& a = s_apps[i];
    if (RaiseRunning(i))
        return;
    NavitelEpoch(a);
    WaitSnap();
    PROCESS_INFORMATION pi;
#ifdef UNDER_CE
    LPSTARTUPINFO si = NULL;          // must be NULL on Windows CE
    wchar_t cmd[200];                 // CE passes just the arguments
    wcscpy(cmd, a.params);
    wchar_t* args = cmd[0] ? cmd : NULL;
#else
    STARTUPINFO sib;
    memset(&sib, 0, sizeof(sib));
    sib.cb = sizeof(sib);
    LPSTARTUPINFO si = &sib;          // desktop Windows requires it
    wchar_t cmd[MAX_PATH + 204];      // desktop: the program name comes first
    _snwprintf(cmd, MAX_PATH + 204, L"\"%s\" %s", a.path, a.params);
    wchar_t* args = cmd;
#endif
    if (a.exists && CreateProcess(a.path, args, NULL, NULL, FALSE, 0, NULL, NULL, si, &pi)) {
        CloseHandle(pi.hThread);
        Remember(a.path, pi.hProcess, pi.dwProcessId);
        WaitStart(i, pi.dwProcessId);
        VLog(L"приложения: %s - запущена, процесс %08X; жду окно", a.name, pi.dwProcessId);
        _snwprintf(s_status, 96, L"запускается: %s", a.name);
    } else {
        _snwprintf(s_status, 96, L"не запускается: %s", a.name);
    }
}

// Window of the program being started: by class/title from apps.txt, otherwise any visible
// top-level window of its process.

static BOOL CALLBACK EnumApp(HWND h, LPARAM lp)
{
    if (h == s_wnd || (!s_findHidden && !IsWindowVisible(h)) || GetParent(h))
        return TRUE;
    static const App none = App();
    const App& a = s_waitApp >= 0 ? s_apps[s_waitApp] : none;
    bool match;
    if (a.wclass[0] || a.wtitle[0]) {
        wchar_t cls[64] = L"", title[96] = L"";
        GetClassName(h, cls, 64);
        GetWindowText(h, title, 96);
        match = (!a.wclass[0] || !wcscmp(cls, a.wclass)) && (!a.wtitle[0] || !wcscmp(title, a.wtitle));
    } else {
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        match = pid && pid == s_waitPid;
    }
    if (match) {
        ((FindApp*)lp)->found = h;
        return FALSE;
    }
    return TRUE;
}

static void StopGuard()
{
    KillTimer(s_wnd, TIMER_GUARD);
    if (s_guard && s_guardOwned)
        CloseHandle(s_guard);
    s_guard = NULL;
}

static void StartGuard(DWORD pid)
{
    StopGuard();
    s_guard = ProcHandle(pid, &s_guardOwned);
    s_guardPid = pid;
    if (s_guard)
        SetTimer(s_wnd, TIMER_GUARD, kGuardMs, NULL);
}

struct Guarded { HWND h[16]; int n; };

static BOOL CALLBACK EnumGuard(HWND h, LPARAM lp)
{
    Guarded* g = (Guarded*)lp;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid == s_guardPid && IsWindowVisible(h) && !(GetWindowLong(h, GWL_EXSTYLE) & WS_EX_TOPMOST) && g->n < 16)
        g->h[g->n++] = h;
    return TRUE;
}

// Programs we raised stay above everything: put them back into the normal z-order.
static void DropRaised()
{
    for (int i = 0; i < s_raisedCount; i++)
        if (IsWindow(s_raised[i]))
            SetWindowPos(s_raised[i], HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    s_raisedCount = 0;
}

// Android Auto's screen in front (VestaAuto's own window): the phone shows a call there itself.
static bool AaInFront()
{
    wchar_t cls[32];
    HWND fg = GetForegroundWindow();
    return fg && GetClassName(fg, cls, 32) && !wcscmp(cls, L"VestaAutoOwn_Wnd");
}

// An incoming call (the user 2026-11-17: OSMapsCE in front, nothing to answer with on the unit): VestaHome over any
// program but Android Auto (callwin.cpp); the window in front remembered and given back when the call is over, if nobody went elsewhere meanwhile.
static HWND s_callPrev;

static void HomeFront()   // VestaHome over any program
{
#ifdef UNDER_CE
    ShowWindow(s_wnd, SW_SHOW);
    SetWindowPos(s_wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
#else
    ShowWindow(s_wnd, IsIconic(s_wnd) ? SW_RESTORE : SW_SHOW);
#endif
    SetForegroundWindow(s_wnd);
}

static void CallFront()
{
    HWND fg = GetForegroundWindow();
    if (IsWindowVisible(s_wnd) && fg == s_wnd)
        return;
    s_callPrev = fg;
    VLog(L"звонок: VestaHome вперёд поверх окна %08X", (unsigned)(UINT_PTR)fg);
    HomeFront();
}

static void CallGiveBack()
{
    HWND p = s_callPrev;
    s_callPrev = NULL;
    if (!p || p == s_wnd || !IsWindow(p) || !IsWindowVisible(p) || GetForegroundWindow() != s_wnd)
        return;
    VLog(L"звонок окончен: вперёд снова окно %08X", (unsigned)(UINT_PTR)p);
    SetWindowPos(p, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    SetForegroundWindow(p);
}

// MUTE twice (the user 2026-11-12: "all the windows but VestaHome away"): the programs started from here and the one in
// front hidden, under the rest - their tile starts them again: their hidden window comes back (RunApp, s_findHidden).
static void HideOthers(HWND front)
{
    int n = 0;
    for (int i = 0; i <= s_raisedCount; i++) {
        HWND h = i < s_raisedCount ? s_raised[i] : front;
        if (!h || h == s_wnd || !IsWindow(h) || !IsWindowVisible(h) || GetParent(h))
            continue;
        SetWindowPos(h, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        ShowWindow(h, SW_HIDE);
        n++;
    }
    s_raisedCount = 0;
    VLog(L"MUTE дважды: окон убрано %d", n);
    if (n && s_plugVoice) {   // an add-on hidden with the voice channel held (DoomCE, HU 2026-12-20: the knob and the
        if (!s_voice)         // wheel keys stayed the navigator's till the restart) - let go here too
            NaviVoice(false);
        s_plugVoice = false;
        VLog(L"MUTE дважды: голос навигации дополнения отпущен");
    }
}

// A raised program stuck on top (sheet 22: Navitel's exit - its process stayed, at 0 % CPU, its window over all,
// "the system hung"): its windows asked (WM_NULL, 300 ms) every 2 s; none visible or none answering for kStuckMs -
// it goes under, VestaHome comes forward, the user told where to end it.
enum { kStuckMs = 15000 };
typedef LRESULT (WINAPI* SendTimeoutFn)(HWND, UINT, WPARAM, LPARAM, UINT, UINT, PDWORD_PTR);

static BOOL CALLBACK EnumGuardTop(HWND h, LPARAM lp)   // the guarded process's top visible window
{
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid == s_guardPid && IsWindowVisible(h)) {
        *(HWND*)lp = h;
        return FALSE;
    }
    return TRUE;
}

// The guarded program's windows into the log, each once: class, title, its controls' texts (the user 2026-11-05:
// Navitel flashes an error window at its exit, too fast to read).
struct WinSeen { HWND h[32]; int n; DWORD pid; };
static WinSeen s_winSeen;

static void WinTexts(HWND w, wchar_t* s)   // its controls' texts (300 chars), " | " before each (CE: no EnumChildWindows)
{
    for (HWND h = GetWindow(w, GW_CHILD); h; h = GetWindow(h, GW_HWNDNEXT)) {
        wchar_t t[80];
        int n = (int)wcslen(s);
        if (GetWindowText(h, t, 80) > 0 && n < 300 - 84) {
            _snwprintf(s + n, 300 - n, L" | %s", t);
            s[299] = 0;
        }
    }
}

static BOOL CALLBACK EnumGuardNew(HWND h, LPARAM)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid != s_guardPid || !IsWindowVisible(h))
        return TRUE;
    for (int i = 0; i < s_winSeen.n; i++)
        if (s_winSeen.h[i] == h)
            return TRUE;
    if (s_winSeen.n < 32)
        s_winSeen.h[s_winSeen.n++] = h;
    wchar_t cls[48], title[80], text[300];
    cls[0] = title[0] = text[0] = 0;
    GetClassName(h, cls, 48);
    GetWindowText(h, title, 80);
    WinTexts(h, text);
    VLog(L"приложения: окно %08X «%s» (%s)%s", pid, title, cls, text);
    return TRUE;
}

static void LogNewWindows()
{
    if (s_winSeen.pid != s_guardPid) {
        s_winSeen.n = 0;
        s_winSeen.pid = s_guardPid;
    }
    EnumWindows(EnumGuardNew, 0);
}

static bool PlugOwnsPid(DWORD pid);   // (vh_plugins.inc)

static bool GuardStuck()   // (every 0.5 s, VestaHome not in front) true: just given up on
{
    static DWORD s_badSince, s_ticks;
#ifdef UNDER_CE
    static SendTimeoutFn s_send = (SendTimeoutFn)GetProcAddress(GetModuleHandle(L"coredll.dll"), L"SendMessageTimeout");
#else
    static SendTimeoutFn s_send = (SendTimeoutFn)GetProcAddress(GetModuleHandle(L"user32.dll"), "SendMessageTimeoutW");
#endif
    if (++s_ticks % 4)
        return false;
    HWND top = NULL;
    EnumWindows(EnumGuardTop, (LPARAM)&top);
    DWORD_PTR r;
    // a connected add-on is alive (HU 2026-11-14: OSMapsCE, drawing 5 frames a second, sent under twice in a drive -
    // its WM_NULL timed out for 15 s; why is not known): never given up on, "Задачи" ends it if need be
    bool ok = top && (!s_send || PlugOwnsPid(s_guardPid) || s_send(top, WM_NULL, 0, 0, SMTO_NORMAL, 300, &r));
    // no window of its own, but another program's in front (HU 2026-11-14-3: TetherProbe watching in the background
    // brought VestaHome over VestaAuto's video): nothing hidden by it - left alone
    DWORD fgPid = 0;
    HWND fg = GetForegroundWindow();
    if (fg)
        GetWindowThreadProcessId(fg, &fgPid);
    if (!top && fgPid && fgPid != GetCurrentProcessId() && fgPid != s_guardPid)
        ok = true;
    if (ok) {
        s_badSince = 0;
        return false;
    }
    if (!s_badSince)
        s_badSince = GetTickCount() | 1;
    if (GetTickCount() - s_badSince < kStuckMs)
        return false;
    s_badSince = 0;
    VLog(L"приложения: процесс %08X %s 15 с, но не завершился - VestaHome вперёд", s_guardPid,
         top ? L"не отвечает" : L"без окон");
    StopGuard();
    DropRaised();
    SetForegroundWindow(s_wnd);
    wcscpy(s_status, top ? L"программа не отвечает: Задачи → Завершить" : L"программа не закрылась: Задачи → Завершить");
    InvalidateRect(s_wnd, NULL, FALSE);
    return true;
}

// Every 0.5 s while a raised program runs: its windows that are not topmost (a new dialog) are raised,
// bottom one first so that their order stays; not while VestaHome is in front (the program stepped aside).
// When it has closed, VestaHome (under it all the time) gets the focus back.
static void OnGuardTimer()
{
    if (!Alive(s_guard)) {
        StopGuard();
        DropRaised();
        SetForegroundWindow(s_wnd);
        InvalidateRect(s_wnd, NULL, FALSE);
        return;
    }
    LogNewWindows();
    DWORD fgPid = 0;
    HWND fg = GetForegroundWindow();
    if (fg)
        GetWindowThreadProcessId(fg, &fgPid);
    if (!GuardRaises(fg == s_wnd, RvcShown(), fgPid == s_guardPid, PlugOwnsPid(fgPid)))
        return;
    if (GuardStuck())
        return;
    Guarded g;
    g.n = 0;
    EnumWindows(EnumGuard, (LPARAM)&g);   // top to bottom
    for (int k = g.n - 1; k >= 0; k--) {
        SetWindowPos(g.h[k], HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        if (s_raisedCount < kMaxRaised)
            s_raised[s_raisedCount++] = g.h[k];
    }
}

// A program's window on top of everything, guarded while its program runs.
static void RaiseWindow(HWND h)
{
#ifndef UNDER_CE
    if (IsIconic(h))   // (minimized: the PC only - on CE a hidden window is shown by SWP_SHOWWINDOW)
        ShowWindow(h, SW_RESTORE);
#endif
    SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    SetForegroundWindow(h);
    if (s_raisedCount < kMaxRaised)
        s_raised[s_raisedCount++] = h;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    StartGuard(pid);
}

static BOOL CALLBACK EnumNew(HWND h, LPARAM lp)   // a window that came after the start (AppWinNew)
{
    DWORD pid = 0;
    wchar_t cls[48] = L"";
    if (!IsWindowVisible(h) || GetParent(h) || !GetWindowThreadProcessId(h, &pid))
        return TRUE;
    GetClassName(h, cls, 48);
    if (!AppWinNew(&s_waitSnap, pid, GetCurrentProcessId(), cls))
        return TRUE;
    *(HWND*)lp = h;
    return FALSE;
}

// Every 300 ms while a started program's window is awaited (VestaCore vappwait.h AppWaitStep); each outcome into the log.
static void OnWaitTimer()
{
    if (s_waitApp == -1) {
        WaitStop();
        return;
    }
    if (RvcShown())   // (the rear camera's: nothing over it, the wait goes on)
        return;
    FindApp f = { NULL };
    EnumWindows(EnumApp, (LPARAM)&f);
    HWND fresh = NULL;
    EnumWindows(EnumNew, (LPARAM)&fresh);
    DWORD el = GetTickCount() - s_waitTick;
    bool exited = s_waitProc && !Alive(s_waitProc);
    bool left = s_screen != s_waitScreen && s_screen != S_VOLUME;   // (the volume's window over it: not elsewhere)
    int step = AppWaitStep(left, f.found != NULL, fresh != NULL, exited, el);
    if (step == AW_WAIT)
        return;
    wchar_t why[96];
    _snwprintf(why, 96, step == AW_RAISE ? L"её окно через %u мс" : exited ? L"новое окно через %u мс (процесс %08X завершился)"
               : L"новое окно через %u мс (процесс %08X без окна)", el, s_waitPid);
    why[95] = 0;
    HWND h = step == AW_RAISE ? f.found : step == AW_RAISE_NEW ? fresh : NULL;
    if (h) {
        AppWinLog(why, h);
        RaiseWindow(h);
        s_status[0] = 0;
    } else if (step == AW_LEFT) {
        VLog(L"приложения: %s - ожидание окна снято через %u мс: открыт другой экран", WaitName(), el);
    } else {
        VLog(L"приложения: %s - окно не найдено за %u мс (процесс %08X %s, новых окон нет)", WaitName(), el, s_waitPid,
             exited ? L"завершился" : L"работает");
        _snwprintf(s_status, 96, L"окно не найдено: %s", WaitName());
    }
    WaitStop();
}

// ---- shortcut editor

static void OpenEditor(int i)
{
    s_editIdx = i;
    if (i >= 0)
        s_edit = s_apps[i];
    else
        memset(&s_edit, 0, sizeof(s_edit));
    s_edit.icon = NULL;   // the icons stay owned by s_apps
    s_edit.img.px = NULL;
    s_delArmed = false;
    s_status[0] = 0;
    s_screen = S_EDIT;
}

// Writes the list, reads it back (icons, "no file" marks) and returns to the apps screen.
static void FinishEdit()
{
    bool ok = SaveApps();
    LoadApps();
    s_screen = S_APPS;
    if (s_page >= AppsPages())
        s_page = AppsPages() - 1;
    if (ok)
        s_status[0] = 0;
    else
        wcscpy(s_status, L"не удалось записать apps.txt");
}

static void SaveEdit()
{
    if (!s_edit.name[0] || !s_edit.path[0]) {
        wcscpy(s_status, L"нужны название и программа");
        return;
    }
    if (s_editIdx < 0) {
        s_apps[s_appCount++] = s_edit;
    } else {
        HICON icon = s_apps[s_editIdx].icon;   // freed by the reload in FinishEdit
        Img img = s_apps[s_editIdx].img;
        s_apps[s_editIdx] = s_edit;
        s_apps[s_editIdx].icon = icon;
        s_apps[s_editIdx].img = img;
    }
    FinishEdit();
}

static void DeleteEdit()
{
    FreeAppIcon(s_apps[s_editIdx]);
    memmove(&s_apps[s_editIdx], &s_apps[s_editIdx + 1], (s_appCount - s_editIdx - 1) * sizeof(App));
    s_appCount--;
    s_waitApp = -1;   // indices moved: stop waiting for a window of a started program
    s_delArmed = false;
    FinishEdit();
}

static void OpenKeysFor(wchar_t* target, int cap, const wchar_t* title, Screen back)
{
    s_keysTarget = target;
    s_keysTitle = title;
    s_keysBack = back;
    bool en = s_kbd.k.en;   // (the language as left)
    VKeysOpen(&s_kbd.k, target, cap);
    s_kbd.k.en = en;
    s_clipMenu = false;
    s_keysSecret = false;
    s_keysShown = false;
    s_keysNum = NUM_TEXT;
    s_screen = S_KEYS;
}

static void OpenNumFor(wchar_t* target, int cap, const wchar_t* title, Screen back, int kind)   // the digits' keys
{
    OpenKeysFor(target, cap, title, back);
    s_keysNum = kind;
}

static void KeyChar(wchar_t ch)   // a key on the keyboard screen
{
    if (s_keysNum == NUM_TEXT) {
        VKeysType(&s_kbd.k, ch);
        return;
    }
    NumType(s_keysNum, s_kbd.k.text, s_kbd.k.cap, ch);   // (at the end)
    s_kbd.k.cur = (int)wcslen(s_kbd.k.text);
}

static void KeyBack()
{
    if (s_keysNum == NUM_TEXT) {
        VKeysBack(&s_kbd.k);
        return;
    }
    NumBack(s_keysNum, s_kbd.k.text);
    s_kbd.k.cur = (int)wcslen(s_kbd.k.text);
}

static void OpenKeys(int field)
{
    if (field == F_NAME)
        OpenKeysFor(s_edit.name, 47, L"Название", S_EDIT);
    else
        OpenKeysFor(s_edit.params, 199, L"Параметры запуска", S_EDIT);
}

// ---- the clipboard on the keyboard screen (VestaCore vclip): a long press on the text field (TIMER_LONG) shows
// "Copy", "Paste" and "Clear" in its place - a password's (the user 2026-12-07: an add-on's, the broker's) "Paste" and
// "Clear" only, never copied out. The text is copied whole; pasting goes in at the cursor, without line breaks and
// tabs, up to the field's length.

static void ClipCopy()
{
    wcscpy(s_status, !s_keysSecret && VClipPut(s_wnd, s_kbd.k.text) ? L"скопировано" : L"не скопировано");
}

static void ClipPaste()
{
    int n = (int)wcslen(s_kbd.k.text), cap = s_kbd.k.cap;
    bool got = false;
    wchar_t* clip = VClipGet(s_wnd);
    for (const wchar_t* p = clip; p && *p && n < cap; p++)
        if (*p >= L' ') {
            VKeysType(&s_kbd.k, *p);   // at the cursor (a password's: its end)
            n++;
            got = true;
        }
    if (clip) {
        memset(clip, 0, wcslen(clip) * sizeof(wchar_t));   // (it may be a password)
        free(clip);
    }
    wcscpy(s_status, got ? L"вставлено" : L"в буфере нет текста");
}

static void CfgKeysDone();

static void KeysDone()
{
    wcscpy(s_keysTarget, s_kbd.k.text);
    if (!s_keysSecret)   // (a password keeps its spaces)
        Trim(s_keysTarget);
    s_screen = s_keysBack;
    if (s_keysTarget == s_plugText)
        PlugTextDone();
    else if (s_keysBack != S_EDIT)
        CfgKeysDone();
}

static int CmpFiles(const void* pa, const void* pb)
{
    const FileEnt* a = (const FileEnt*)pa;
    const FileEnt* b = (const FileEnt*)pb;
    if (a->dir != b->dir)
        return a->dir ? -1 : 1;
    return _wcsicmp(a->name, b->name);
}

static bool HasExt(const wchar_t* name, const wchar_t* ext)
{
    int n = (int)wcslen(name);
    return n > 4 && !_wcsicmp(name + n - 4, ext);
}

// Folders and .exe files of s_fdir (for an icon: .png, .ico, .exe, .dll; for the cameras: .txt), folders first.
static void ListDir()
{
    s_fileCount = 0;
    s_filePage = 0;
    wchar_t mask[MAX_PATH];
    _snwprintf(mask, MAX_PATH, L"%s*", s_fdir);
    WIN32_FIND_DATA fd;
    HANDLE h = FindFirstFile(mask, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        bool dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        int n = (int)wcslen(fd.cFileName);
        if (n >= 100 || !wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L".."))
            continue;
        bool want = s_filesFor == F_TEXT ? HasExt(fd.cFileName, L".ini") || HasExt(fd.cFileName, L".txt") ||
                                           HasExt(fd.cFileName, L".cfg")
                  : s_filesFor == F_CAMS ? HasExt(fd.cFileName, L".txt") : HasExt(fd.cFileName, L".exe") ||
                    (s_filesFor == F_ICON && (HasExt(fd.cFileName, L".png") || HasExt(fd.cFileName, L".ico") ||
                                              HasExt(fd.cFileName, L".dll")));
        if (!dir && !want)
            continue;
        s_files[s_fileCount].dir = dir;
        wcscpy(s_files[s_fileCount].name, fd.cFileName);
        s_fileCount++;
    } while (s_fileCount < kMaxFiles && FindNextFile(h, &fd));
    FindClose(h);
    qsort(s_files, s_fileCount, sizeof(FileEnt), CmpFiles);
}

// Points the browser at the folder of file, if it has one that exists.
static bool BrowseFolderOf(const wchar_t* file)
{
    const wchar_t* slash = wcsrchr(file, L'\\');
    if (!slash || slash == file)
        return false;
    wchar_t dir[MAX_PATH];
    int n = (int)(slash - file);
    wcsncpy(dir, file, n);
    dir[n] = 0;
    DWORD attr = GetFileAttributes(dir);
    if (attr == 0xFFFFFFFF || !(attr & FILE_ATTRIBUTE_DIRECTORY))
        return false;
    wcscpy(s_fdir, dir);
    wcscat(s_fdir, L"\\");
    return true;
}

// For the program the browser opens in its folder, otherwise at the root. For the icon: in the current
// icon's folder, otherwise our Icons\ folder, otherwise the program's folder.
static void UserWgDir(wchar_t* dir);                               // (vh_userwidgets.inc)
static bool TeOpen(const wchar_t* path, Screen back, bool widget);   // (vh_textedit.inc)

static void OpenFiles(int field)
{
    s_filesFor = field;
    wcscpy(s_fdir, L"\\");
    wchar_t icons[MAX_PATH];
    _snwprintf(icons, MAX_PATH, L"%sIcons\\", s_dir);
    if (field == F_ICON) {
        wchar_t cur[MAX_PATH];
        if (s_edit.iconPath[0] == L'\\' || wcschr(s_edit.iconPath, L':') || !s_edit.iconPath[0])
            wcscpy(cur, s_edit.iconPath);
        else
            _snwprintf(cur, MAX_PATH, L"%s%s", s_dir, s_edit.iconPath);
        if (!(cur[0] && BrowseFolderOf(cur)) && !BrowseFolderOf(icons))
            BrowseFolderOf(s_edit.path);
    } else if (field == F_TEXT) {   // the user widgets' folder, else ours
        wchar_t uw[MAX_PATH];
        UserWgDir(uw);
        if (!BrowseFolderOf(uw))
            BrowseFolderOf(s_dir);
    } else if (field == F_CAMS) {
        wchar_t cur[MAX_PATH];
        if (s_cfg.camFile[0] == L'\\' || wcschr(s_cfg.camFile, L':'))
            wcscpy(cur, s_cfg.camFile);
        else
            _snwprintf(cur, MAX_PATH, L"%s%s", s_dir, s_cfg.camFile);
        if (!BrowseFolderOf(cur))
            BrowseFolderOf(s_dir);
    } else {
        BrowseFolderOf(s_edit.path);
    }
    ListDir();
    s_screen = S_FILES;
}

static void UpDir()
{
    int n = (int)wcslen(s_fdir);
    if (n <= 1)
        return;   // already at the root
    s_fdir[n - 1] = 0;
    wchar_t* slash = wcsrchr(s_fdir, L'\\');
    if (slash)
        slash[1] = 0;
    else
        wcscpy(s_fdir, L"\\");
    ListDir();
}

// A folder opens; an exe becomes the program, and names the shortcut if it has no name yet.
static void PickFile(int i)
{
    const FileEnt& f = s_files[i];
    if (wcslen(s_fdir) + wcslen(f.name) + 2 >= MAX_PATH)
        return;
    if (f.dir) {
        wcscat(s_fdir, f.name);
        wcscat(s_fdir, L"\\");
        ListDir();
        return;
    }
    if (s_filesFor == F_TEXT) {   // into the editor; VestaHome.ini is its settings' own (it writes it itself)
        wchar_t path[MAX_PATH];
        _snwprintf(path, MAX_PATH, L"%s%s", s_fdir, f.name);
        path[MAX_PATH - 1] = 0;
        if (!_wcsicmp(f.name, L"VestaHome.ini"))
            wcscpy(s_status, L"VestaHome.ini меняется в Настройках");
        else
            TeOpen(path, S_FILES, false);
        return;
    }
    if (s_filesFor == F_CAMS) {   // like the icon: relative inside our folder
        int n = (int)wcslen(s_dir);
        _snwprintf(s_cfg.camFile, MAX_PATH, L"%s%s", _wcsnicmp(s_fdir, s_dir, n) ? s_fdir : s_fdir + n, f.name);
        s_cfg.camFile[MAX_PATH - 1] = 0;
        SaveCfg();
        s_camLoaded = false;   // read again at the next fix
        s_screen = S_WSET_SPEED;
        return;
    }
    if (s_filesFor == F_ICON) {   // inside our folder kept relative: survives a move of the card's folders
        int n = (int)wcslen(s_dir);
        if (!_wcsnicmp(s_fdir, s_dir, n))
            _snwprintf(s_edit.iconPath, MAX_PATH, L"%s%s", s_fdir + n, f.name);
        else
            _snwprintf(s_edit.iconPath, MAX_PATH, L"%s%s", s_fdir, f.name);
        s_edit.iconPath[MAX_PATH - 1] = 0;
        s_screen = S_EDIT;
        return;
    }
    wcscpy(s_edit.path, s_fdir);
    wcscat(s_edit.path, f.name);
    if (!s_edit.name[0]) {
        wcsncpy(s_edit.name, f.name, 47);
        s_edit.name[47] = 0;
        int n = (int)wcslen(s_edit.name);
        if (n > 4 && !_wcsicmp(s_edit.name + n - 4, L".exe"))
            s_edit.name[n - 4] = 0;
    }
    s_screen = S_EDIT;
}

// ---- programs: screens

// A program's icon: its own picture or icon, otherwise its first letter in a ring.
static void AppIcon(HDC dc, const App& a, int x, int y, int size, bool d)
{
    int w = PxAspX(size, s_asp), ix = x + (size - w) / 2;   // (square on the unit, as Ico's)
    if (a.img.px) {
        DrawImg(a.img, ix, y, w, size);
    } else if (a.icon) {
        DrawIconEx(dc, ix, y, a.icon, w, size, 0, NULL, DI_NORMAL);
    } else {
        wchar_t letter[2] = { a.name[0], 0 };
        Pen ring(dc, ix, y, size, d ? kInk : kText, w);
        ring.Circle(24, 24, 20);
        T(dc, x + size / 2, y + size * 42 / 64, letter, size * 26 / 64, d ? kInk : kText, 700, AL_MID);
    }
}

// Apps, a main screen: under the top bar a strip of two buttons with captions, "Изменить" (edit mode) and "Диспетчер"
// (the task manager) - the user 2026-11-19, variant B: in the top bar they hid its messages; then program tiles
// 184 x 130, 4 x 2 per page, the last one "Add" as a dashed empty slot; in edit mode the tiles are framed orange and
// open the editor. Page dots under the tiles.
enum { kAppY = 112, kAppH = 130, kAppStep = 138, kAppStepX = 194 };

// A program's (or an add-on's) tile, 184 x kAppH: orange pressed, else the panel, every corner rounded alike (the
// orange facet of the top right corner gone - the user 2026-12-01); outlined - the edit mode.
static void AppTile(HDC dc, int x, int y, bool d, bool outline)
{
    R(dc, x, y, 184, kAppH, 18, d ? kOrange : kPanel, d || !outline ? CLR_INVALID : kOrange);
}

// A shortcut carried in the edit mode (the user 2026-12-29): the list's order follows the finger - its place kept
// dashed, the others make room; saved when put down.
static int  s_appCarry = -1;        // its place in s_apps, -1 none
static int  s_appCarryDx, s_appCarryDy;   // the finger in its tile
static bool s_appMoved;

static void AppCarryPlace()
{
    int to = SlotAt(s_vt.x, s_vt.y, 16, kAppY, kAppStepX, kAppStep, s_page, s_appCount);
    if (to == s_appCarry)
        return;
    ItemMove(s_apps, sizeof(App), s_appCarry, to);
    s_appCarry = to;
    s_appMoved = true;
}

static bool AppCarry()   // the finger drags: a tile it began on is taken, then follows it; false: none
{
    if (s_appCarry < 0) {
        if (s_screen != S_APPS || !s_editMode || s_pressed < 0 || s_btns[s_pressed].action != A_RUN)
            return false;
        s_appCarry = s_btns[s_pressed].arg;
        s_appCarryDx = s_vt.px - s_btns[s_pressed].rc.left;
        s_appCarryDy = s_vt.py - s_btns[s_pressed].rc.top;
        s_appMoved = false;
        s_pressed = -1;
        if (s_waitApp >= 0)   // (the places change: no more waiting for a started program's window)
            WaitStop();
        CarryStart(0);
    }
    AppCarryPlace();
    if (CarryMoved())
        Redraw();
    return true;
}

static int AppCarryPages() { return (s_appCount + kAppsPerPage - 1) / kAppsPerPage; }   // (not the "Add" tile's own)

static void AppCarryTurn(int dir)
{
    int to = s_page + dir;
    if (to < 0 || to >= AppCarryPages())
        return;
    s_page = to;
    AppCarryPlace();
}

static void AppDrop()
{
    s_appCarry = -1;
    if (s_appMoved && !SaveApps())
        wcscpy(s_status, L"не удалось записать apps.txt");
}

static void AppFace(HDC dc, const App& a, int x, int y, bool d)   // a tile's icon and name
{
    AppIcon(dc, a, x + 60, y + 16, 64, d);
    T(dc, x + 92, y + 110, a.exists ? a.name : L"нет файла", 15, d ? kInk : a.exists ? kMuted : kDim,
      d ? 700 : 600, AL_MID, 168);
}

static void DrawApps(HDC dc)
{
    Frame(dc, s_editMode ? L"Приложения · Изменение" : L"Приложения", A_BACK);
    Button(dc, 430, 60, 170, 44, L"Изменить", s_editMode ? B_SEL : B_N, IC_EDIT, 16, 24, A_EDITMODE);
    Button(dc, 612, 60, 172, 44, L"Диспетчер", B_N, IC_TASKS, 16, 24, A_SCREEN, S_TASKS);
    if (s_editMode && s_appCount > 0) {
        T(dc, 24, 80, L"Нажмите ярлык — изменить", 13, kMuted, 400, AL_START, 396);
        T(dc, 24, 98, L"Тяните — переставить, к краю — на другую страницу", 13, kMuted, 400, AL_START, 396);
    }
    int first = s_page * kAppsPerPage;
    int tiles = s_appCount + (s_appCount < kMaxApps ? 1 : 0);
    for (int k = 0; k < kAppsPerPage && first + k < tiles; k++) {
        int i = first + k, x = 16 + (k % 4) * kAppStepX, y = kAppY + (k / 4) * kAppStep;
        if (i == s_appCarry) {
            DashRect(dc, x, y, 184, kAppH, 18, kOrange);
            continue;
        }
        if (i == s_appCount) {   // "Add"
            bool d = Zone(x, y, 184, kAppH, A_ADD);
            if (d)
                R(dc, x, y, 184, kAppH, 14, kOrange);
            else
                DashRect(dc, x, y, 184, kAppH, 14, kLine);
            Ico(dc, IC_ADD, x + 68, y + 22, 48, d ? kInk : kDim);
            T(dc, x + 92, y + 110, L"Добавить", 15, d ? kInk : kDim, 600, AL_MID);
            continue;
        }
        bool d = Zone(x, y, 184, kAppH, A_RUN, i);
        AppTile(dc, x, y, d, s_editMode);
        AppFace(dc, s_apps[i], x, y, d);
    }
    if (s_appCount == 0) {
        EmptyList(dc, 16 + 194 + 8, kAppY + 38, 560, L"Список программ пуст",   // (right of the "Add" tile: over it
                  L"Нажмите «Добавить» или впишите программы в apps.txt");     // before - HU photo 2026-11-23)
    }
    PageDots(dc, s_page, AppsPages());
    if (s_appCarry >= 0) {
        int x = s_vt.x - s_appCarryDx, y = s_vt.y - s_appCarryDy;
        AppTile(dc, x, y, false, true);
        AppFace(dc, s_apps[s_appCarry], x, y, false);
        CarryArrows(dc, kAppY + 74, s_page, AppCarryPages());
    }
}

static const wchar_t* kFieldCaption[4] = { L"Название", L"Программа", L"Параметры запуска", L"Иконка" };
static const wchar_t* kFieldEmpty[4] = { L"нажмите, чтобы ввести", L"нажмите, чтобы выбрать exe", L"нет",
    L"своя у программы; нажмите, чтобы выбрать png, ico или exe" };

// One shortcut: four fields (keyboard or file browser behind each), cancel / delete / save. A chosen icon has a
// "reset" button at the end of its field. (Its "sound with the radio" checkbox was removed 2026-11-08: the user -
// the card's music played together with Bluetooth's; prompts per prompt only, as CityGuide's and OSMapsCE's.)
enum { kEditH = 62, kEditStep = 68 };
static void DrawEdit(HDC dc)
{
    Frame(dc, s_editIdx < 0 ? L"Новый ярлык" : L"Изменить ярлык", A_CANCEL);
    for (int k = 0; k < 4; k++) {
        int y = 68 + k * kEditStep;
        const wchar_t* v = k == F_NAME ? s_edit.name : k == F_PATH ? s_edit.path :
                           k == F_PARAMS ? s_edit.params : s_edit.iconPath;
        bool reset = k == F_ICON && v[0];
        int w = reset ? 640 : 768;
        bool d = Zone(16, y, w, kEditH, A_FIELD, k);
        R(dc, 16, y, w, kEditH, 16, d ? kOrange : kPanel);
        T(dc, 36, y + 23, kFieldCaption[k], 13, d ? kInk : kMuted, 700);
        if (v[0])
            TTail(dc, 36, y + 50, v, 21, d ? kInk : kText, 700, w - 88);
        else
            T(dc, 36, y + 50, kFieldEmpty[k], 18, d ? kInk : kDim, 400, AL_START, w - 88);
        Ico(dc, IC_NEXT, 16 + w - 48, y + 15, 32, d ? kInk : kMuted);
        if (reset)
            Button(dc, 668, y, 116, kEditH, L"Сброс", B_N, IC_NONE, 17, 0, A_NOICON);
    }
    Dock(dc);
    if (s_editIdx >= 0)   // the second press deletes
        Button(dc, 330, 410, 220, 58, s_delArmed ? L"Точно удалить?" : L"Удалить", s_delArmed ? B_FILL : B_N,
               IC_NONE, 18, 0, A_DELETE);
    Button(dc, 564, 410, 220, 58, L"Сохранить", B_PRI, IC_NONE, 18, 0, A_SAVE);
}

// On-screen keyboard (like the mockup's Wi-Fi keyboard): the field and "Done" on top, 4 rows of 12 keys,
// then Shift, language, space, backspace.
// The digits' keys (s_keysNum): 1-9 and 0 as a phone's, backspace; the dot and the minus for coordinates.
static void NumKey(HDC dc, int x, int y, wchar_t ch)
{
    wchar_t s[2] = { ch == L'-' ? L'\x2212' : ch, 0 };
    bool d = Zone(x, y, 148, 72, A_CHAR, ch);
    R(dc, x, y, 148, 72, 14, d ? kOrange : kPanel);
    T(dc, x + 74, y + 48, s, 30, d ? kInk : kText, 700, AL_MID);
}

static void DrawNumPad(HDC dc)
{
    static const wchar_t kPad[] = L"123456789";
    for (int i = 0; i < 9; i++)
        NumKey(dc, 168 + (i % 3) * 156, 146 + (i / 3) * 80, kPad[i]);
    if (NumKeyShown(s_keysNum, L'.'))
        NumKey(dc, 168, 386, L'.');
    NumKey(dc, 324, 386, L'0');
    Button(dc, 480, 386, 148, 72, NULL, B_FILL, IC_BKSP, 18, 36, A_BKSP);
    if (NumKeyShown(s_keysNum, L'-'))
        NumKey(dc, 636, 146, L'-');
}

static void DrawKeys(HDC dc)
{
    Frame(dc, s_keysTitle, A_CANCEL);
    if (s_clipMenu) {   // after a long press on the field, in its place; any other tap closes it
        bool copy = s_kbd.k.text[0] && !s_keysSecret;   // (a password: never copied out)
        Button(dc, 16, 68, 194, 60, L"Копировать", copy ? B_FILL : B_DIS, IC_NONE, 17, 0, copy ? A_CLIPCOPY : A_NONE);
        Button(dc, 219, 68, 194, 60, L"Вставить", B_FILL, IC_NONE, 17, 0, A_CLIPPASTE);
        Button(dc, 422, 68, 194, 60, L"Очистить", s_kbd.k.text[0] ? B_FILL : B_DIS, IC_NONE, 17, 0,
               s_kbd.k.text[0] ? A_CLIPCLEAR : A_NONE);
    } else if (s_keysSecret) {   // dots for the characters (or they, the eye on), the last that fit, the cursor after
        Zone(16, 68, 536, 70, A_KEYFIELD);   // held still: paste / clear (the cursor stays at the end)
        R(dc, 16, 68, 600, 60, 16, kPanel);
        Button(dc, 556, 72, 56, 52, NULL, s_keysShown ? B_SEL : B_N, s_keysShown ? IC_EYE : IC_EYE_OFF, 15, 26,
               A_KEYEYE);   // (crossed out: hidden)
        wchar_t dots[VKEYS_MAX];
        int n = (int)wcslen(s_kbd.k.text);
        for (int i = 0; i < n; i++)
            dots[i] = s_keysShown ? s_kbd.k.text[i] : L'•';
        HGDIOBJ of = SelectObject(dc, Font(26, 700));
        SIZE sz = { 0, 0 };
        int from = 0;
        while (from < n && GetTextExtentPoint32(dc, dots + from, n - from, &sz) && sz.cx > kKeyFieldW - 64)
            from++;
        SelectObject(dc, of);
        dots[n] = 0;
        T(dc, kKeyFieldX, 104, dots + from, 26, kText, 700);
        int cx = kKeyFieldX + (from < n ? (int)sz.cx : 0);
        R(dc, cx - 1, 76, 3, 34, 0, kOrange);
    } else {
        Zone(16, 68, 600, 70, A_KEYFIELD);   // the finger: the cursor (WndProc); held still: copy / paste
        R(dc, 16, 68, 600, 60, 16, kPanel);
        HGDIOBJ of = SelectObject(dc, Font(26, 700));
        int cx = kKeyFieldX + VKeysLayout(&s_kbd.k, dc, kKeyFieldW);
        SelectObject(dc, of);
        wchar_t shown[VKEYS_MAX];
        wcsncpy(shown, s_kbd.k.text + s_kbd.k.view, s_kbd.k.visN);
        shown[s_kbd.k.visN] = 0;
        T(dc, kKeyFieldX, 104, shown, 26, kText, 700);
        if (s_kbd.k.view > 0)   // more on the left / the right
            T(dc, 20, 104, L"‹", 22, kOrange, 700);
        if (s_kbd.k.view + s_kbd.k.visN < (int)wcslen(s_kbd.k.text))
            T(dc, 604, 104, L"›", 22, kOrange, 700);
        R(dc, cx - 1, 76, 3, 34, 0, kOrange);   // the cursor and its handle under the line, for the finger
        Disc(dc, cx, 124, 13, kOrange);
        R(dc, cx - 1, 108, 3, 6, 0, kOrange);
    }
    Button(dc, 628, 68, 156, 60, L"Готово", B_PRI, IC_NONE, 18, 0, A_OK);
    if (s_keysNum != NUM_TEXT) {
        DrawNumPad(dc);
        return;
    }
    SetRect(&s_kbd.area, 13, 140, 788, 468);   // a PC's rows (VestaCore vkeys: 13, 13, 11, 10), then the bottom row
    RECT k;
    for (int r = 0; r < VKEYS_ROWS; r++)
        for (int c = 0; c < VKeysRowLen(&s_kbd.k, r); c++) {
            VKbdKeyRect(&s_kbd, r * 16 + c, &k);
            int x = k.left, y = k.top, w = k.right - k.left, h = k.bottom - k.top;
            wchar_t ch[2] = { VKeysChar(&s_kbd.k, r, c), 0 }, o[2], s1[2] = { 0, 0 }, s2[2] = { 0, 0 };
            bool d = Zone(x, y, w, h, A_CHAR, ch[0]);
            R(dc, x, y, w, h, 14, d ? kOrange : kPanel);
            T(dc, x + w / 2, y + h - 16, ch, 24, d ? kInk : kText, 700, AL_MID);
            int n = VKeysAlts(&s_kbd.k, r, c, o);   // the others, a long press: the second right, the third left
            s1[0] = n > 0 ? o[0] : 0;
            s2[0] = n > 1 ? o[1] : 0;
            T(dc, x + w - 10, y + 20, s1, 15, d ? kInk : kMuted, 600, AL_MID);
            T(dc, x + 10, y + 20, s2, 15, d ? kInk : kMuted, 600, AL_MID);
        }
    VKbdKeyRect(&s_kbd, VKB_SHIFT, &k);
    Button(dc, k.left, k.top, k.right - k.left, k.bottom - k.top, NULL, s_kbd.k.shift ? B_SEL : B_FILL, IC_SHIFT, 18,
           32, A_SHIFT);
    VKbdKeyRect(&s_kbd, VKB_LANG, &k);
    Button(dc, k.left, k.top, k.right - k.left, k.bottom - k.top, s_kbd.k.en ? L"ENG" : L"Рус", B_FILL, IC_NONE, 20,
           0, A_LANG);
    VKbdKeyRect(&s_kbd, VKB_SPACE, &k);
    bool d = Zone(k.left, k.top, k.right - k.left, k.bottom - k.top, A_CHAR, L' ');
    R(dc, k.left, k.top, k.right - k.left, k.bottom - k.top, 14, d ? kOrange : kPanel);
    R(dc, (k.left + k.right) / 2 - 68, k.bottom - 26, 136, 4, 2, d ? kInk : kMuted);
    VKbdKeyRect(&s_kbd, VKB_BACK, &k);
    Button(dc, k.left, k.top, k.right - k.left, k.bottom - k.top, NULL, B_FILL, IC_BKSP, 18, 36, A_BKSP);
    if (s_kbBubble.n > 0) {   // a key held: its others over it, the one under the finger on orange
        const KbBubble& b = s_kbBubble;
        R(dc, b.x - 4, b.y - 4, b.n * kKeyW + 8, 68, 16, kLine);
        for (int i = 0; i < b.n; i++) {
            wchar_t ch[2] = { b.ch[i], 0 };
            R(dc, b.x + i * kKeyW, b.y, kKeyW, 60, 12, i == b.sel ? kOrange : kPanel);
            T(dc, b.x + i * kKeyW + kKeyW / 2, b.y + 44, ch, 28, i == b.sel ? kInk : kText, 700, AL_MID);
        }
    }
}

// Choosing the program: the folder's path, folders and .exe files 2 x 5 per page.
static void DrawFiles(HDC dc)
{
    Frame(dc, s_filesFor == F_ICON ? L"Выбор иконки" : s_filesFor == F_CAMS ? L"Файл камер"
              : s_filesFor == F_TEXT ? L"Текстовые файлы (.ini, .txt, .cfg)" : L"Выбор программы",
          A_CANCEL);
    // the path line as the media's lists (the user 2026-10-24): "‹" one level up, then the path to here
    if (wcslen(s_fdir) > 1)
        IconBtn(dc, IC_BACK, 16, 68, 28, kMuted, A_UP);
    TTail(dc, 60, 90, s_fdir, 16, kText, 700, 724);
    int first = s_filePage * kFilesPerPage;
    for (int k = 0; k < kFilesPerPage && first + k < s_fileCount; k++) {
        const FileEnt& f = s_files[first + k];   // folders stand out
        ListRow(dc, 16 + (k / 4) * 388, 116 + (k % 4) * kRowStep, 380, kRowH, f.name, NULL, L_N,
                f.dir ? IC_FOLDER : IC_FILE, NULL, NULL, A_FILE, first + k, f.dir ? kOrange : CLR_INVALID);
    }
    if (s_fileCount == 0)
        EmptyList(dc, 40, 150, 720, s_filesFor == F_ICON ? L"Здесь нет папок и иконок" : s_filesFor == F_TEXT ?
                  L"Здесь нет папок и текстовых файлов" : s_filesFor == F_CAMS ?
                  L"Здесь нет папок и .txt" : L"Здесь нет папок и программ");
    Dock(dc);
    Button(dc, 488, 412, 120, 52, L"Отмена", B_N, IC_NONE, 17, 0, A_CANCEL);   // (left of the pages' arrows)
    ListPages(dc, s_filePage, FilePages());
}
