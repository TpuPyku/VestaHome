// vh_netlogo.inc - part of home.cpp (included there, in order; after vh_radiologo.inc: its worker's parts): the internet
// radio station's logo (the user 2026-12-17). Once a station's stream is ready (NET_READY) its picture is asked for,
// once: radio-browser.info's favicon of the station - a catalogue one by its id, ours (radio.txt) by its address, then
// by its exact name (netlogo.h) - downloaded and checked as the FM logos (RadioPicSave) and kept in RadioLogos\net\
// <key>.png / .jpg (the SD card's content, else the partition's: RadioNetDir), kNlFiles at most (the oldest go). None
// found: into RadioLogos\net_miss.txt (the FM's misses' file), not asked again for RDB_MISS_DAYS; no net: asked again
// after kRlNetRetryMs. Shown where the song has no cover: the player's picture, the "now playing" widgets.
enum { kNlFiles = 100 };

static CRITICAL_SECTION s_nlCs;
static HANDLE    s_nlEv;
static NcStation s_nlWant;                      // the station asked for (under s_nlCs)
static char      s_nlTried[kRlTried][RDB_KEY];  // the UI thread's: asked this session (RadioAskedBefore)
static int       s_nlTriedN;
static DWORD     s_nlNoNetTick;                 // the worker's last "no net"
static char      s_nlShown[kNlKey] = "\x01";    // the key whose logo is in s_nlPic ("\x01": none asked yet)
static Pic       s_nlPic, s_nlSized[kRlSizes], s_nlBack;   // (as s_rlPic: 32-bit, kRlSize at most; its copies)

// The logo file of key in either content folder, a .png or a .jpg; false none.
static bool NetLogoFile(const char* key, wchar_t* path)
{
    wchar_t dirs[2][MAX_PATH];
    int nd = key[0] ? VhContentDirs(L"RadioLogos", dirs) : 0;
    for (int i = 0; i < nd * 2; i++) {
        _snwprintf(path, MAX_PATH, L"%snet\\%S.%s", dirs[i / 2], key, i % 2 ? L"jpg" : L"png");
        path[MAX_PATH - 1] = 0;
        if (GetFileAttributes(path) != 0xFFFFFFFF)
            return true;
    }
    return false;
}

// The station's picture: by its id, its address, its name in turn (the first answer with one); saved as stem's.
// 1 saved, 0 none (a miss), -1 no net.
static int NetLogoFetch(const NcStation& s, const wchar_t* stem)
{
    for (int step = 0; step < kNlSteps; step++) {
        char path[1300], host[64], pic[300];
        NlPath(s, step, path, sizeof(path));
        if (!path[0])
            continue;
        int len = 0;
        unsigned char* json = RadioNetGet(path, &len);
        if (!json)
            return -1;
        bool tls = false, found = NlFavicon((const char*)json, host, sizeof(host), pic, sizeof(pic), &tls);
        free(json);
        if (found)
            return RadioPicSave(host, tls, pic, stem, s.name) ? 1 : 0;
    }
    VLog(L"радио: логотип «%s» - в каталоге нет станции с картинкой", s.name);
    return 0;
}

static DWORD WINAPI NetLogoThread(LPVOID)
{
    for (;;) {
        WaitForSingleObject(s_nlEv, INFINITE);
        NcStation s;
        EnterCriticalSection(&s_nlCs);
        s = s_nlWant;
        LeaveCriticalSection(&s_nlCs);
        char key[kNlKey];
        NlKey(s, key);
        wchar_t dir[MAX_PATH], net[MAX_PATH], stem[MAX_PATH];
        RadioNetDirMade(dir);
        if (!key[0] || RadioNetMissed(dir, key))
            continue;
        _snwprintf(net, MAX_PATH, L"%snet", dir);
        CreateDirectory(net, NULL);
        _snwprintf(stem, MAX_PATH, L"%s\\%S", net, key);
        int got = NetLogoFetch(s, stem);
        if (got < 0)
            s_nlNoNetTick = GetTickCount() | 1;
        else if (got == 0)
            RadioNetMiss(dir, key);
        else
            NcCachePrune(net, L"*.*", kNlFiles);   // (the cache bounded: the oldest logos go)
        PostMessage(s_wnd, WM_APP_RADIOLOGO, got, 1);
        Sleep(3000);   // (one search in three seconds at most)
    }
    return 0;
}

// The station whose stream got ready: its logo asked for when there is no file of it (once this session; no net:
// again after kRlNetRetryMs).
static void NetLogoWant(const NcStation& s)
{
    char key[kNlKey];
    wchar_t path[MAX_PATH];
    NlKey(s, key);
    if (!key[0] || NetLogoFile(key, path) || RadioAskedBefore(s_nlTried, &s_nlTriedN, &s_nlNoNetTick, key))
        return;
    VLog(L"радио: логотипа «%s» нет - ищу в каталоге (%S)", s.name, key);
    if (!s_nlEv) {
        InitializeCriticalSection(&s_nlCs);
        s_nlEv = CreateEvent(NULL, FALSE, FALSE, NULL);
        HANDLE t = CreateThread(NULL, 0, NetLogoThread, NULL, 0, NULL);
        if (t)
            CloseHandle(t);
    }
    EnterCriticalSection(&s_nlCs);
    s_nlWant = s;
    LeaveCriticalSection(&s_nlCs);
    SetEvent(s_nlEv);
}

// WM_APP_RADIOLOGO from this worker: a logo saved - read again at the next frame.
static bool NetLogoTake(int saved)
{
    if (saved != 1)
        return false;
    strcpy(s_nlShown, "\x01");
    return true;
}

// The station chosen's logo in s_nlPic (read when the station changes or a logo came); false none.
static bool NetLogoReady()
{
    char key[kNlKey] = "";
    if (NetCur())
        NlKey(s_netNow, key);
    if (strcmp(key, s_nlShown)) {
        strcpy(s_nlShown, key);
        RadioPicsFree(&s_nlPic, s_nlSized, &s_nlBack);
        wchar_t path[MAX_PATH];
        if (NetLogoFile(key, path))
            PicLoad(path, kRlSize, kRlSize, false, 0, false, &s_nlPic, NULL, NULL, true);
    }
    return s_nlPic.px32 != NULL;
}

// The logo s x s at x, y, its corners rounded by rad; false: none (the caller draws its own).
static bool NetLogoArt(int x, int y, int s, int rad)
{
    return NetLogoReady() && PicSized(s_nlPic, s_nlSized, kRlSizes, x, y, s, rad);
}
