// vh_camdl.inc - part of home.cpp (included there, in order): the speed camera base download.

// ---- the speed camera base from openSpeedcam (the user 2026-12-02; speedcamonline.ru's export is gone since its
// hosting's crash 2.11.2026): newnavitel.blogspot.com's open file per country on Google Drive, as OSMapsCE's PC loader
// takes it (camnav.h: a 303 to drive.usercontent.google.com, then the file; Russia's 7.5 MB, renewed weekly). Read as a
// stream and parsed piece by piece (never whole in memory): only the chosen kinds' cameras go to speedcam.tmp (Russia's
// ~88 000 lines, ~3.5 MB), which becomes speedcam.txt only when every chosen country came whole (its Content-Length),
// as the cameras file (not Google's page) and with cameras in it - else the old base stays. The window is told by
// WM_APP_CAM (the progress; wp = 1: done well), which takes the file.
#define WM_APP_CAM (WM_APP + 12)
static volatile LONG s_dlBusy;
static wchar_t       s_dlStatus[100];   // the download's progress or result
static DWORD         s_dlTry;           // tick of the last automatic attempt

static void ToggleCountry(int c)
{
    s_cfg.camCountries ^= 1 << c;
    SaveCfg();
}

static void ToggleCamKind(int kind)   // kind: a CAMK_ bit
{
    s_cfg.camKinds ^= kind;
    SaveCfg();
}

static void CountriesText(wchar_t* s, int n)
{
    CamNavNames(s_cfg.camCountries, s, n);
    if (!s[0])
        _snwprintf(s, n, L"страна не выбрана");
    s[n - 1] = 0;
}

static int Today()
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    return t.wYear * 10000 + t.wMonth * 100 + t.wDay;
}

// speedcam.tmp written through a buffer (one line per WriteFile would be ~90 000 calls for Russia).
struct CamOut { HANDLE h; char buf[8192]; int n; bool ok; };
static CamOut s_camOut;   // (one download at a time: s_dlBusy)

static bool CamOutFlush(CamOut* o)
{
    DWORD w = 0;
    if (o->n && (!WriteFile(o->h, o->buf, o->n, &w, NULL) || w != (DWORD)o->n))
        o->ok = false;
    o->n = 0;
    return o->ok;
}

static bool CamOutEmit(void* ctx, const char* s, int n)
{
    CamOut* o = (CamOut*)ctx;
    if (o->n + n > (int)sizeof(o->buf) && !CamOutFlush(o))
        return false;
    memcpy(o->buf + o->n, s, n);
    o->n += n;
    return true;
}

static void CamProgress(int c, int got, int len, int cams)
{
    if (len > 0)
        _snwprintf(s_dlStatus, 100, L"%s: %d %% · камер %d", kCamNavCountries[c].name, (int)((__int64)got * 100 / len),
                   cams);
    else
        _snwprintf(s_dlStatus, 100, L"%s: %d КБ · камер %d", kCamNavCountries[c].name, got / 1024, cams);
    s_dlStatus[99] = 0;
    PostMessage(s_wnd, WM_APP_CAM, 0, 0);
}

// How a country's file ended: NULL - whole, the cameras file, written; else why not.
static const wchar_t* CamCountryEnd(CamNavParse* p, bool fed, int got, int len)
{
    bool ended = fed && CamNavEnd(p, CamOutEmit, &s_camOut);
    if (!s_camOut.ok)
        return L"не записать speedcam.tmp";
    if (p->state < 0)
        return L"пришёл не файл камер (страница Google?)";
    if (len >= 0 && got != len)
        return L"файл пришёл не целиком";
    return ended ? NULL : L"пришёл не файл камер";
}

// One country's file into speedcam.tmp; *cams counts the lines written. NULL when it came whole, else why not.
static const wchar_t* CamCountry(int c, int kinds, int* cams)
{
    char url[160];
    CamNavUrl(c, url, sizeof(url));
    _snwprintf(s_dlStatus, 100, L"%s: соединение…", kCamNavCountries[c].name);
    PostMessage(s_wnd, WM_APP_CAM, 0, 0);
    int err = 0, metaint = 0;
    char name[8], type[64];
    HttpStream* h = HttpStreamOpen(url, &err, &metaint, name, sizeof(name), type, sizeof(type));
    if (!h)
        return NetErrorText(err);
    int len = HttpStreamLength(h), got = 0, shown = 0;
    CamNavParse p;
    CamNavStart(&p, kinds);
    static char buf[16384];
    bool fed = true;
    for (int n; fed && (n = HttpStreamRead(h, buf, sizeof(buf))) > 0;) {
        fed = CamNavFeed(&p, buf, n, CamOutEmit, &s_camOut);
        got += n;
        if (got - shown >= 256 * 1024) {
            shown = got;
            CamProgress(c, got, len, *cams + p.cams);
        }
    }
    HttpStreamClose(h);
    const wchar_t* why = CamCountryEnd(&p, fed, got, len);
    VLog(L"база камер: %S - %d из %d Б, камер %d%s%s", kCamNavCountries[c].code, got, len, p.cams, why ? L": " : L"",
         why ? why : L"");
    *cams += p.cams;
    return why;
}

// The chosen countries one by one into speedcam.tmp; NULL when all came, else why not.
static const wchar_t* CamCountries(const wchar_t* tmp, int countries, int kinds, int* cams)
{
    s_camOut.h = CreateFile(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    s_camOut.n = 0;
    s_camOut.ok = s_camOut.h != INVALID_HANDLE_VALUE;
    CamOutEmit(&s_camOut, kCamNavHeader, (int)strlen(kCamNavHeader));
    const wchar_t* why = s_camOut.ok ? NULL : L"не записать speedcam.tmp";
    for (int c = 0; !why && c < CN_COUNT; c++)
        if (countries & 1 << c)
            why = CamCountry(c, kinds, cams);
    if (!why && !CamOutFlush(&s_camOut))
        why = L"не записать speedcam.tmp";
    if (s_camOut.h != INVALID_HANDLE_VALUE)
        CloseHandle(s_camOut.h);
    if (!why && !*cams)
        why = L"в файле нет камер выбранных типов";
    return why;
}

static DWORD WINAPI CamDownloadThread(LPVOID)
{
    VLog(L"поток базы камер: id %08X", (unsigned)GetCurrentThreadId());
    int countries = s_cfg.camCountries, kinds = s_cfg.camKinds, cams = 0;
    wchar_t tmp[MAX_PATH], dir[MAX_PATH], dst[MAX_PATH];
    _snwprintf(dir, MAX_PATH, L"%s%s", s_dir, kCamFolder);
    CreateDirectory(dir, NULL);   // not in the release: made by the first download
    _snwprintf(tmp, MAX_PATH, L"%sspeedcam.tmp", dir);
    _snwprintf(dst, MAX_PATH, L"%s%s", s_dir, kCamDefault);
    const wchar_t* why = CamCountries(tmp, countries, kinds, &cams);
    if (!why) {
        DeleteFile(dst);
        if (!MoveFile(tmp, dst))
            why = L"не заменить speedcam.txt";
    }
    if (why) {
        DeleteFile(tmp);
        _snwprintf(s_dlStatus, 100, L"не скачалось: %s", why);
    } else {
        _snwprintf(s_dlStatus, 100, L"загружено камер: %d", cams);
    }
    s_dlStatus[99] = 0;
    s_dlBusy = 0;
    PostMessage(s_wnd, WM_APP_CAM, why ? 0 : 1, 0);
    return 0;
}

static void CamDownload()
{
    if (!s_cfg.camCountries || !s_cfg.camKinds) {
        wcscpy(s_dlStatus, !s_cfg.camCountries ? L"выберите страну" : L"выберите типы камер");
        return;
    }
    if (InterlockedExchange((LONG*)&s_dlBusy, 1))
        return;
    wcscpy(s_dlStatus, L"соединение…");
    HANDLE h = CreateThread(NULL, 0, CamDownloadThread, NULL, 0, NULL);
    if (h)
        CloseHandle(h);
    else
        s_dlBusy = 0;
}

// The download has finished well: speedcam\speedcam.txt becomes the camera file, read again.
static void CamDownloaded()
{
    wcscpy(s_cfg.camFile, kCamDefault);
    s_cfg.camUpdated = Today();
    SaveCfg();
    s_camLoaded = false;
    double lat, lon;
    if (HerePlace(10000, &lat, &lon) != PLACE_NONE)   // (the fix, else the last place, else home)
        LoadCams(lat, lon);
}

// Once a week by itself when the setting is on (tried again in an hour if the network isn't there) - only a base
// downloaded once by hand (2026-12-02: a country is chosen from the start now, and Russia's file is 7.5 MB).
static void CamAutoUpdate()
{
    if (!s_cfg.camWeekly || !s_cfg.camUpdated || !s_cfg.camCountries || !s_cfg.camKinds || s_dlBusy ||
        GetTickCount() - s_dlTry < 3600000)
        return;
    if (YmdDays(Today()) - YmdDays(s_cfg.camUpdated) < 7)
        return;
    s_dlTry = GetTickCount();
    CamDownload();
}

// The bottom strip: the download's state; first, when the cameras come from OSMapsCE's maps (vh_speedcam.inc), that.
static void CamDlStrip(wchar_t* s, int n)
{
    if (!s_dlStatus[0] && s_cfg.camUpdated)
        _snwprintf(s_dlStatus, 100, L"обновлено %02d.%02d.%04d", s_cfg.camUpdated % 100, s_cfg.camUpdated / 100 % 100,
                   s_cfg.camUpdated / 10000);
    const wchar_t* st = s_dlStatus[0] ? s_dlStatus : L"файл speedcam\\speedcam.txt в папке VestaHome";
    if (s_camLoaded && s_camMapFiles)
        _snwprintf(s, n, L"камеры сейчас из карт OSMapsCE (openspeedcam.net): %d в 150 км · %s", s_camCount, st);
    else
        _snwprintf(s, n, L"%s", st);
    s[n - 1] = 0;
}

static void ScrCamDl(HDC dc)
{
    static const wchar_t* kinds[3] = { L"Камеры скорости", L"Светофоры", L"Мобильные засады" };
    Frame(dc, L"База камер · openSpeedcam");
    Panel(dc, 16, 64, 768, 330);
    T(dc, 36, 80, L"Страны", 19, kText, 700);
    for (int c = 0; c < CN_COUNT; c++)
        Button(dc, 28 + c * 188, 112, 180, 44, kCamNavCountries[c].name, s_cfg.camCountries & 1 << c ? B_SEL : B_N,
               IC_NONE, 14, 0, A_CAMCTRY, c);
    T(dc, 36, 176, L"Типы камер", 19, kText, 700);
    for (int k = 0; k < 3; k++)
        Button(dc, 28 + k * 250, 208, 242, 44, kinds[k], s_cfg.camKinds & 1 << k ? B_SEL : B_N, IC_NONE, 14, 0,
               A_CAMKIND, 1 << k);
    T(dc, 36, 284, L"Открытые файлы openSpeedcam.net с newnavitel.blogspot.com, обновляются раз в неделю.", 13, kMuted,
      730);
    T(dc, 36, 306, L"Россия — 7,5 МБ. В файл камер VestaHome попадают только камеры выбранных типов.", 13, kMuted, 730);
    Dock(dc);
    wchar_t s[200];
    CamDlStrip(s, 200);
    TWrap(dc, 96, 436, s, 13, kMuted, 400, 288, 2, 16);   // the bottom strip, right of "back"
    Button(dc, 392, 410, 176, 58, L"Раз в неделю", s_on[T_CAM_WEEKLY] ? B_SEL : B_N, IC_REFRESH, 13, 24, A_TOGGLE,
           T_CAM_WEEKLY);
    Button(dc, 576, 410, 208, 58, s_dlBusy ? L"Загрузка…" : L"Скачать", s_dlBusy ? B_DIS : B_PRI, IC_NONE, 18, 0,
           s_dlBusy ? A_NONE : A_CAMDL);
}
