// vh_settings.inc - part of home.cpp (included there, in order): the settings: VestaHome.ini.

// ---------------------------------------------------------------- services: settings, GPS, weather, cameras


// ---- settings: VestaHome.ini next to the exe (UTF-8, key=value). The unit resets its registry on every boot;
// only the card keeps them.
static const char* kProvKey[W_COUNT] = { "openmeteo", "owm", "yandex" };   // anything else (old wttr, gismeteo): Open-Meteo

// The main screen's widgets (DrawHome's table follows them; the ini names them). The Dusk mockup's new ones (the user
// 2026-12-11: new widgets, the old ones stay): the speed with its arc, the plates of the weather, the trip, the traffic.
enum { WG_MEDIA, WG_SPEED, WG_RADIO, WG_WEATHER, WG_APPS, WG_TRIP, WG_CLIMATE, WG_DATE, WG_PHONE, WG_CAR, WG_NAVI,
       WG_MEDIA2, WG_MEDIA3, WG_SPEED2, WG_WXPILL, WG_TRIPPILL, WG_TRAFPILL, WG_CLOCK, WG_COUNT };
static const wchar_t* kWgKey[WG_COUNT] = { L"media", L"speed", L"radio", L"weather", L"apps", L"trip", L"climate",
                                           L"date", L"phone", L"car", L"navi", L"media2", L"media3", L"speed2",
                                           L"wxpill", L"trippill", L"trafpill", L"clock" };
static const int kWgNew = 1 << WG_MEDIA2 | 1 << WG_MEDIA3 | 1 << WG_SPEED2 | 1 << WG_WXPILL | 1 << WG_TRIPPILL |
                          1 << WG_TRAFPILL | 1 << WG_CLOCK;   // hidden until asked for (an ini of before: its screen as it was)

// The user's widgets (VHContent\VHWidgets\*.ini, UserWidgetsScan): ids after the built-in ones, keys
// "u.<file name>". A script (MortScript) writes the data file, VestaHome only reads and draws it.
// The add-ons' widgets (vh_plugins.inc, API 3: VestaTrip's sensors - dozens) after them: kWgPlug ids in all, each
// id costs only its place and order here (its data: the add-on's own array, as many as it declared); before them
// VestaHome's own OBD2 widgets, drawn as theirs (obdwg.h: kWgOwn).
#include "obdwg.h"
enum { kWgUser = 8, kWgOwn = kObdWgMax, kWgPlug = 160, kWgMax = WG_COUNT + kWgUser + kWgOwn + kWgPlug };
enum { kHomeRaw = 1200, kHomeGrid = 2400 };   // home.widgets / home.grid kept (characters)
struct UserWg {
    wchar_t  key[40], title[40], dir[MAX_PATH], data[MAX_PATH], tap[MAX_PATH], start[MAX_PATH];
    wchar_t  file[MAX_PATH];        // its .ini's name (the text editor opens it)
    Icon     ic;
    bool     wide, have, big;        // big: 2 x 2 (an add-on's picture widget)
    int      refresh, state;        // refresh: seconds between reads; state: 0 none, 1 ok, 2 warn, 3 alert
    DWORD    readTick;
    FILETIME dataTime;              // the data file's write time last read
    wchar_t  value[24], unit[24], text[2][96];
    // HTTPS through VestaHome (UserWgFetch): url, every (s), the raw answer saved to resp, what to take from it
    // (fields 0 value, 1 unit, 2 text, 3 text2, 4 state: "start|end" markers) and the fixed parts ("%s" = taken)
    char     url[512];
    int      every;
    DWORD    fetchTick;
    wchar_t  resp[MAX_PATH], from[5][64], fixed[5][96];
};
static UserWg s_uw[kWgUser];
static int    s_uwCount;
static int    s_pwCount;   // the add-ons' widgets on the list (vh_plugins.inc PlugWidgetsAppend): ids after s_uw's

static int WgCount() { return WG_COUNT + s_uwCount + s_pwCount; }
static int WgPlugOf(int id) { return id - WG_COUNT - s_uwCount; }   // an add-on widget's place on its list, < 0: not one
static const wchar_t* PlugWgKey(int k);   // (vh_plugins.inc: "p:<add-on>.<widget>")
static const wchar_t* WgKey(int id)
{
    return id < WG_COUNT ? kWgKey[id] : WgPlugOf(id) < 0 ? s_uw[id - WG_COUNT].key : PlugWgKey(WgPlugOf(id));
}

enum { kNmeaComMin = 5, kNmeaComMax = 9 };   // the navigators' port: its numbers

struct Cfg {
    int     weatherProv;
    wchar_t weatherKey[W_COUNT][64];   // API key per provider (Open-Meteo needs none)
    bool    weatherGps;                // the place where the car is; without a fix the home point
    int     weatherMain;               // the widget's big number: WXM_NET the internet's, WXM_CAR the car's (wxmain.h)
    wchar_t homeName[48];
    int btAutoConnect, btAutoAnswer;   // the stack's options, -1 never set (VestaStub applies them at each boot)
    int pbAuto;                        // the kept phone book refreshed at each connect (the user 2026-11-12: off)
    bool btVirtualDown;                // Android's virtual call "10000000" put down (the user 2026-11-24: off)
    wchar_t tones[kToneSlots][kToneSlotLen];   // the keypad in a call: the saved tone sequences (tonequeue.h), open in
    bool    tonesLocked;                       // memory, sealed in the file; sealed by another unit: kept as it was
    wchar_t tonesSealed[300];
    bool wifiCoex;                     // the Wi-Fi driver's coexistence with BT, CoexEnable (the probe 2026-11-28: on)
    wchar_t btName[32];                // the unit's Bluetooth name (VestaStub writes it before the stack starts)
    double  homeLat, homeLon;          // both 0 = not set
    double  lastLat, lastLon;          // the last place the GPS told (placepick.h), both 0 = none yet
    wchar_t gpsPort[16];               // the shell's NMEA port, only read
    DWORD   gpsBaud;                   // 0 = leave the speed the shell set
    bool    gpsTime;                   // set the clock from GPS
    bool    gpsGuard;                  // "Защита от ложного GPS": GPS moves the clock 10 min at most (clockfix.h)
    __int64 timeSaved;                 // the clock saved last (s, local, FILETIME / 1e7; 0 none): the start raises to it
    int     tzMin;                     // local time = UTC + this (minutes): the unit's own zone resets with the registry
    bool    camAlert, camSound;
    int     camOver;          // the beep: -1 always, else only above the camera's limit + camOver km/h
    int     camVol;           // the beep's level, BEEP_QUIET..BEEP_LOUD (soundlost.h; the user 2026-12-17)
    int     camOverBy;        // the threshold typed for the "over" mode (kept while "always" is chosen)
    int     beepDev;          // the beep's waveOut device, -1 = WAVE_MAPPER (2026-10-17: which one the MCU mixes?)
    int     camDist;                   // m, 0 = by speed
    wchar_t camFile[MAX_PATH];         // the camera file (iGO / Navitel), relative = from the exe's folder
    int     camCountries;              // the countries whose camera base is downloaded (camnav.h: 1 << CN_RU...)
    int     camKinds;                  // the camera kinds kept from it (camnav.h CAMK_: static, red-light, ambushes)
    bool    camWeekly;                 // download them again once a week
    int     camUpdated;                // yyyymmdd of the last download, 0 = never
    int     yaDay, yaCount;            // Yandex weather requests made on that day (yyyymmdd): its limit, see YaTake
    int     eq[3];                     // equalizer low, mid, high: -6..6 (what was last sent to the MCU)
    int     eqMode;                    // 0 the coarse one (the MCU's), 1 the fine one (ours, vh_eq.inc)
    int     eqFine[EQ_BANDS];          // the fine one's gains, tenths of a dB
    int     eqCoarse[3];               // the coarse one's bands kept while the fine one is on
    int     balance, fader;            // -8..8, 0 = centre (CAudioFieldDlg)
    wchar_t musicDir[MAX_PATH];        // the player's folder and track, to come back to
    wchar_t musicFile[MAX_PATH];
    int     musicPos;                  // the place in that track, s (musicpos.h)
    int     videoPos;                  // the place in videoFile, s (the same)
    bool    shuffle;
    int     repeat;                    // RPT_* (playorder.h): off, the folder, the track, everything
    bool    musicTree;                 // the playlist takes the subfolders too ("ИГРАТЬ ВСЁ")
    wchar_t videoDir[MAX_PATH];        // the video player's folder and file
    wchar_t videoFile[MAX_PATH];
    bool    videoStretch;              // fill the window instead of keeping the proportions
    bool    videoMoving;               // the picture also while the car moves
    bool    videoWheelSeek;            // the wheel's up / down in a video: 10 s, not the next / previous one
    bool    nmeaPort;                  // COM6 for the navigators: the GPS stream's NMEA only (VestaNMEA.dll)
    int     nmeaCom;                   // its number: kNmeaComMin..kNmeaComMax (vh_gps.inc)
    bool    wifiOn;                    // the Wi-Fi radio (wifi.cpp WifiEnable)
    int     saverMin;                  // the screen saver after this many minutes untouched, 0 = never
    int     carSens[3];                // the car widget's lines: sensors (kCarSensor), -1 none
    int     tank;                      // the fuel tank, L (the range from OBD's level): Vesta 55
    double  odoKm;                     // the odometer: typed, then counted on (TripTick); -1 not typed
    double  svcKm;                     // the odometer at the last service (ТО, service.h)
    int     svcYmd;                    // its date, yyyymmdd (0 not known)
    int     svcEvery;                  // the service interval, km (typed; 0: none - service.h ServiceEveryOf)
    bool    time12;                   // the clock 12 h (else 24 h)
    int     startMax;                  // the volume at the start: no louder than this (VestaHome's own), 0 = no cap
    bool    loud;                      // the MCU's loudness as last set or reported (0x310A)
    bool    volAlgo;                   // the shell's "Алгоритм изменения громкости" as last set (the MCU tells not)
    bool    naviMix;                   // Navitel's voice over the radio (navimix.h): off by default
    int     keyVol;                    // the navigation's / the keys' volume (SendRadioKeyVolData), -1 not set yet
    bool    naviVolFix;                // the navigator's voice volume fixed (SendRadioNaviVol, the CAN panel's NaviVolFix)
    int     naviVol;                   // its value, 0..10
    int     nightBy;                   // day and night's "Авто" by NB_* (lightnight.h): 0 the sun (default), the lights
    int     themeMode, lightMode;      // our colours and maps / the unit's backlight: 0 by the sun, 1 day, 2 night
    int     accent;                    // the accent: kVAccents' index, VTHEME_ACCENTS - the theme's own
    wchar_t theme[kThemeName];         // the theme: a folder in VHContent\Skin, "" the standard (shown from the start)
    int     saverBg;                   // the saver's background: 0 the mosaic with the accent's spot, 1 its own picture,
                                       // 2 black with the backlight off (saverdark.h, the user 2026-12-01)
    wchar_t saverFile[MAX_PATH];       // that picture (inside our folder relative; the example: the headlights)
    int     saverDimDay, saverDimNight;   // the saver's picture dimmed, % (saverlook.h; 0 as before)
    int     saverInkNight;                // its text and icons at night, % (saverink.h; 60 as before)
    int     saverPlace;                // the clock's place, column + 3 * row (saverlook.h; 4 the middle, as before)
    int     saverShow;                 // SAVER_SHOW_*: the date, the weather, the track (all, as before)
    long    accentRgb;                 // the accent of one's own, 0xRRGGBB (-1 never picked; accent == VTHEME_ACCENTS + 1)
    bool    barLeft;                   // "Панель: Слева" - the main screen's bar on the left (screen.bar=1)
    int     homeOrder[kWgMax];         // the main screen's widgets (WG_*, then the user's) in their order
    wchar_t homeRaw[kHomeRaw];         // home.widgets as read: keeps the user widgets not found now (no card)
    bool    homeHide[kWgMax];          // by id: hidden
    WgBox   homeBox[kWgMax];           // each widget's place on the 6 x 4 grid (wggrid.h), by id; page WG_OFF: none
    wchar_t homeGrid[kHomeGrid];       // home.grid as read / written: "key@page.col.row.WxH,..." (a card's widget kept)
    wchar_t uiScreen[16], uiSource[8];   // the screen and the source last seen (Resume*): "home", "radio"...
    wchar_t uiMedia[16];                 // the media's tab last seen: "music", "netradio", "bt"... (the nav bar)
    wchar_t btLast[18];                // the phone connected last, "A4:E2:87:98:D6:9F"
    int     btOwner;                   // Bluetooth's one device (btowner.h): BTO_PHONE / BTO_OBD
    bool    btPower;                   // Bluetooth on (the proxy's BT_CMD_POWER; ini bt.power)
    bool    obdWifi;                   // the OBD adapter on Wi-Fi (obdtcp.h; ini obd.wifi), not Bluetooth's
    wchar_t obdWifiAddr[24];           // its address and port: "192.168.0.10:35000" (ini obd.wifiaddr)
    wchar_t favs[640];                 // the phone's favourites: "name|number;" each (Phone -> Favourites)
    wchar_t photoDir[MAX_PATH];        // the photos' folder last opened
    wchar_t photoFile[MAX_PATH];       // the picture last viewed there (the start goes back to it)
    int     photoInterval;             // the slide show's seconds
    bool    photoFill, photoSlides, photoAutoRot;   // fill the screen / the slide show on opening / EXIF turn
    bool    wifiApAuto;                // the access point for a phone, automatically (wifi.cpp WifiApSetup)
    bool    wifiApAa;                  // "Для Android Auto": the access point at the phone's request (apaa.h)
    wchar_t wifiApSsid[33], wifiApPass[65];
    bool    rvcInvert;                 // the trajectory bends the other way (the CAN angle's sign)
    int     rvcDelay, rvcPasses;       // the camera a moment late: CD_*, the last reverses (camdelay.h)
    int     rvcLines;                  // the guide lines' look, RVC_LINES_* (VestaCore vrvc.h; "Car", 2026-11-25)
    wchar_t radioStation[64];          // the internet radio's station (its name)
    wchar_t radioUrl[400];             // its address (radio.url), what finds it in its list
    int     radioList;                 // its list: 0 radio.txt, 1 the favourites, 2 the catalogue (radio.list)
    int     wifiCount;                 // the known Wi-Fi networks: WZC forgets them on every boot (the registry)
    wchar_t wifiSsid[kWifiKnown][33];
    wchar_t wifiPass[kWifiKnown][64];  // open in memory; in the file sealed with the unit's key (secret.cpp)
    bool    wifiLocked[kWifiKnown];    // sealed by another unit (or damaged): kept as it was, not used
    wchar_t wifiSealed[kWifiKnown][300];
    int     netOp;                     // the modem's operator: 0 by the SIM (the driver's APN), 1.. MdmOps, then own
    wchar_t netApn[64], netUser[32], netPass[32];   // its APN, login, password (own, or the preset's)
    bool    netAuto;                   // dial when the modem is in, again after the link drops
    bool    panSeen;                   // the BT modem was online once (apaa.h: Android Auto may ask for it)
    int     netMode;                   // the internet over the air (netmode.h): NM_WIFI / NM_PAN; -1 not in the ini
    bool    phoneUsb;                  // the phone by cable: VestaTether.dll registered at the start (Android Auto, modem)
    bool    phoneAny;                  // ... "Режим совместимости": any USB device too (makers not in its list)
};
static Cfg s_cfg;
static const int kSaverMins[5] = { 0, 1, 3, 5, 10 };
static const int kCamDists[4] = { 0, 200, 400, 600 };   // 0 = by speed
// Camera bases live in their own folder next to the exe (kept out of git): downloads and the default file.
static const wchar_t* kCamFolder  = L"speedcam\\";
static const wchar_t* kCamDefault = L"speedcam\\speedcam.txt";

static void CfgDefaults()
{
    memset(&s_cfg, 0, sizeof(s_cfg));
    s_cfg.accent = VTHEME_ACCENTS;   // the theme's own (the standard's: the orange)
    s_cfg.weatherProv = W_OMETEO;
    s_cfg.weatherGps = true;
    wcscpy(s_cfg.gpsPort, L"COM4:");   // the car's GPS (vh_gps.inc GpsPortNow: COM4 without the stock shell, COM5 with it)
    s_cfg.gpsTime = true;
    s_cfg.btAutoConnect = s_cfg.btAutoAnswer = -1;
    s_cfg.tzMin = 180;                            // Moscow
    s_cfg.camAlert = s_cfg.camSound = true;
    s_cfg.camOver = -1;
    s_cfg.camVol = BEEP_MEDIUM;
    s_cfg.camOverBy = 10;
    s_cfg.beepDev = 1;   // "Audio Output" 1: heard over the radio (HU 2026-10-18-2)
    s_cfg.wifiOn = true;
    s_cfg.wifiCoex = true;
    s_cfg.btPower = true;
    s_cfg.netAuto = true;   // (the user 2026-10-30: the modem in - online)
    s_cfg.netMode = -1;     // (not in the ini: by the Wi-Fi's switch - LoadCfg)
    s_cfg.phoneUsb = true;  // (the user 2026-11-15, sheet 38: Android Auto and the modem by cable work - built in)
    s_cfg.nmeaCom = 6;
    s_cfg.saverMin = 5;
    s_cfg.saverInkNight = 60;
    s_cfg.saverPlace = kSaverPlaceMid;
    s_cfg.saverShow = SAVER_SHOW_ALL;
    s_cfg.accentRgb = -1;
    s_cfg.tank = 55;
    wcscpy(s_cfg.obdWifiAddr, OBD_TCP_DEFAULT);
    s_cfg.odoKm = -1;
    s_cfg.startMax = 10;
    s_cfg.keyVol = -1;
    s_cfg.naviVol = 5;
    s_cfg.carSens[0] = 0;   // the speed (CAN), the trip, the unit's board
    s_cfg.carSens[1] = 2;
    s_cfg.carSens[2] = 10;
    s_cfg.photoInterval = 5;
    s_cfg.photoAutoRot = true;
    for (int i = 0; i < WG_COUNT; i++) {
        s_cfg.homeOrder[i] = i;
        s_cfg.homeHide[i] = (kWgNew >> i & 1) != 0;   // (the compact and the tall "now playing": the big one is there)
    }
    wcscpy(s_cfg.wifiApSsid, L"VestaHome");
    wcscpy(s_cfg.saverFile, L"Skin\\saver2.png");   // the example: the headlights
    s_cfg.camDist = 0;
    wcscpy(s_cfg.camFile, kCamDefault);
    s_cfg.camCountries = 1 << CN_RU;
    s_cfg.camKinds = CAMK_SPEED | CAMK_LIGHT;   // (the mobile ambushes: a few hundred, often gone)
    s_cfg.camWeekly = true;
}

static void CfgPath(wchar_t* path)
{
    _snwprintf(path, MAX_PATH, L"%sVestaHome.ini", s_dir);
}

static bool CfgBool(const wchar_t* v) { return v[0] == L'1' || !_wcsicmp(v, L"true") || !_wcsicmp(v, L"yes"); }

static void SaveCfg();

static void CfgTmpPath(wchar_t* path)
{
    _snwprintf(path, MAX_PATH, L"%sVestaHome.tmp", s_dir);
}

// The access point's password kept beside the settings too (the user 2026-12-29: it kept changing, the phone had to be
// told anew): the settings lost or VestaHome put in anew - the same password, not another one made.
static void ApPassPath(wchar_t* path)
{
#ifdef UNDER_CE
    wcscpy(path, L"\\SDMMC\\VestaHome.ap");
#else
    _snwprintf(path, MAX_PATH, L"%sVestaHome.ap", s_dir);
#endif
}

static bool ApPassRead(wchar_t* pass, int cap)   // false: none kept (8..63 characters)
{
    wchar_t path[MAX_PATH];
    ApPassPath(path);
    DWORD size;
    char* b = ReadAll(path, &size);
    int n = b ? (int)size : 0;
    bool ok = n >= 8 && n < cap;
    for (int i = 0; ok && i < n; i++) {
        ok = b[i] > ' ' && b[i] < 127;
        pass[i] = (wchar_t)b[i];
    }
    if (ok)
        pass[n] = 0;
    free(b);
    return ok;
}

static void ApPassKeep(const wchar_t* pass)   // written when another one or none is there
{
    wchar_t was[65], path[MAX_PATH];
    if (ApPassRead(was, 65) && !wcscmp(was, pass))
        return;
    char t[65];
    int n = WideCharToMultiByte(CP_ACP, 0, pass, -1, t, sizeof(t), NULL, NULL) - 1;
    ApPassPath(path);
    HANDLE h = n >= 8 ? CreateFile(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL) : INVALID_HANDLE_VALUE;
    if (h == INVALID_HANDLE_VALUE)
        return;
    DWORD w;
    WriteFile(h, t, n, &w, NULL);
    FlushFileBuffers(h);
    CloseHandle(h);
}

static void ApPassReady()   // at the start: the settings' own, else the kept one, else 8 digits made once
{
    if (!s_cfg.wifiApPass[0]) {
        wchar_t kept[65];
        bool have = ApPassRead(kept, 65);
        if (have) {
            wcscpy(s_cfg.wifiApPass, kept);
        } else {
            srand(GetTickCount() ^ (DWORD)(INT_PTR)s_wnd);
            for (int i = 0; i < 8; i++)
                s_cfg.wifiApPass[i] = (wchar_t)(L'0' + (rand() ^ (GetTickCount() >> i)) % 10);
            s_cfg.wifiApPass[8] = 0;
        }
        VLog(have ? L"wifi: пароль точки доступа - прежний (в настройках его не было)" : L"wifi: пароль точки доступа создан");
        SaveCfg();
    }
    ApPassKeep(s_cfg.wifiApPass);
}

static const wchar_t* ToneSlot(int i)   // a saved tone sequence (the keypad in a call), "" none
{
    return s_cfg.tones[i];
}

// The accent colours (Settings -> General -> Theme, the user 2026-10-23): Lada Vesta's paints - the one table of every
// program, VestaCore vtheme kVAccents; 0 Марс is the design's orange; the theme's own colour a tile after them
// (accentsel.h, the user 2026-12-05).
static COLORREF s_skinAccent = RGB(0xff, 0x6b, 0x1a);   // the skin's (the theme's, or the built-in) accent

// A file of the settings as a full path: kept relative when inside our folder (the saver's picture, the cameras' file)
static void OwnPath(const wchar_t* file, wchar_t* out)
{
    if (file[0] == L'\\' || wcschr(file, L':'))
        wcsncpy(out, file, MAX_PATH - 1);
    else
        _snwprintf(out, MAX_PATH, L"%s%s", s_dir, file);
    out[MAX_PATH - 1] = 0;
}

static void SaverFilePath(wchar_t* out)
{
    OwnPath(s_cfg.saverFile, out);
}

static COLORREF Scale(COLORREF c, int pct)
{
    return RGB(GetRValue(c) * pct / 100, GetGValue(c) * pct / 100, GetBValue(c) * pct / 100);
}

// The accent of the setting into the palette: the accent itself, the tiles' corner and the covers' facets (the
// proportions of the orange ones).
static void ApplyAccent()
{
    static bool kept;
    if (!kept) {
        s_skinAccent = kOrange;
        kept = true;
    }
    static COLORREF facet;   // (user_skin.ini's facet, kept)
    if (s_userFacet && !facet)
        facet = kFacet | 0x01000000;
    // user_skin.ini's accent wins over the one chosen in "Тема" (the user 2026-11-19)
    COLORREF a = s_userAccent ? s_skinAccent
                              : AccentColorOf(s_cfg.accent, kVAccents, VTHEME_ACCENTS, s_skinAccent, s_cfg.accentRgb);
    kOrange = a;
    kFacet = s_userFacet ? facet & 0xFFFFFF : Scale(a, 76);
    kTriOr[0] = Scale(a, 56);
    kTriOr[1] = Scale(a, 76);
    kTriOr[2] = Scale(a, 66);
    kTriOr[3] = Scale(a, 90);
    s_saverSel = s_cfg.saverBg;
    SaverFilePath(s_saverFile);
    s_saverFailed[0] = s_saverFailed[1] = false;   // (a new choice: tried again)
}
static void SaverLookGet(int* dimPct, int* place, int* show)
{
    *dimPct = SaverDimNow(s_cfg.saverDimDay, s_cfg.saverDimNight, s_night);
    *place = s_cfg.saverPlace;
    *show = s_cfg.saverShow;
}

static int SaverInkPct()
{
    return s_night ? s_cfg.saverInkNight : 0;
}

// The accent's name; the theme's own: "как в теме".
static const wchar_t* AccentName()
{
    if (s_cfg.accent == VTHEME_ACCENTS + 1)
        return L"свой";
    return s_cfg.accent >= 0 && s_cfg.accent < VTHEME_ACCENTS ? kVAccents[s_cfg.accent].name : L"как в теме";
}

static ThemeList s_themes;   // the themes there are (ThemesFind: as the page "Тема" opens)
static void ThemesFind(ThemeList* l);   // (vh_skin.inc)

// The theme's name for the screen: "" - the standard.
static const wchar_t* ThemeTitle(const wchar_t* theme)
{
    return theme[0] ? theme : L"Стандартная";
}

// The theme of the page "Тема": its arrows step through the folders of VHContent\Skin (the user 2026-12-05), the
// choice saved; it shows from the next start (the skin is read once).
static void ThemeRow(HDC dc)
{
    static DWORD s_seen;
    if (s_seen != s_screenTick) {   // opened: the folders looked at again (a card may have come)
        s_seen = s_screenTick;
        ThemesFind(&s_themes);
    }
    T(dc, 42, 95, L"Тема", 19, kText, 700);
    Button(dc, 376, 68, 56, 40, NULL, B_N, IC_BACK, 15, 24, A_SKIN, -1);
    Button(dc, 440, 68, 264, 40, ThemeTitle(s_cfg.theme), B_N, IC_NONE, 15, 0, A_SKIN, 1);
    Button(dc, 712, 68, 56, 40, NULL, B_N, IC_NEXT, 15, 24, A_SKIN, 1);
    if (_wcsicmp(s_cfg.theme, s_themeLoaded))
        T(dc, 376, 128, L"Новая тема — после перезапуска: перезагрузите ГУ", 13, kMuted, 400, AL_START, 392);
}

static void ThemeStepTo(int dir)   // A_SKIN: the next theme (1) or the one before (-1)
{
    int i = ThemeStep(ThemeListFind(&s_themes, s_cfg.theme), s_themes.n, dir);
    wcscpy(s_cfg.theme, s_themes.name[i]);
    SaveCfg();
}

static void PhotoOpenDir(const wchar_t* dir);   // (vh_photo.inc)
static wchar_t s_phPrevDir[MAX_PATH];   // the photos' folder before the saver's pick (put back after it)
static bool    s_phPrevSet;
static bool    s_phPickMode;            // the photo browser lists for the saver's pick (no icons)

static void AccentOwnTile(HDC dc, int cx, int cy)   // «Свой»: the wheel's hues round, the colour picked in the middle
{
    for (int i = 0; i < 12; i++) {
        Hsv c = { i * 30, 100, 100 };
        int dx, dy;
        WheelPoint(&c, 18, &dx, &dy);
        unsigned long rgb = HsvRgb(&c);
        Disc(dc, cx + dx, cy + dy, 6, RGB(rgb >> 16, rgb >> 8 & 255, rgb & 255));
    }
    long own = s_cfg.accentRgb;
    Disc(dc, cx, cy, 11, own >= 0 ? RGB(own >> 16, own >> 8 & 255, own & 255) : kPanel2);
}

// Settings -> Screen -> Theme (the Dusk mockup 06c, the user 2026-12-11): the theme, the accent - Lada's 7 paints, the
// theme's own (when not Марс) and «Свой» (its colour wheel: S_SET_ACCENT), 5 a row: a circle of the colour, its name;
// the chosen one soft and ringed. Applied at once (ApplyAccent) and saved.
static void ScrSetTheme(HDC dc)
{
    Settings(dc, S_SET_THEME);
    ThemeRow(dc);
    T(dc, 42, 150, L"Цвет акцента", 18, kText, 700);
    if (s_userAccent)   // (its own colour wins: the choice below does not apply)
        T(dc, kSetR, 150, L"задан в user_skin.ini", 14, kMuted, 400, AL_END);
    int tiles = AccentTiles(kVAccents, VTHEME_ACCENTS, s_skinAccent);
    int shown = AccentShown(s_cfg.accent, kVAccents, VTHEME_ACCENTS, s_skinAccent);
    for (int i = 0; i <= tiles; i++) {   // (the last: «Свой»)
        int x = 40 + (i % 5) * 146, y = 164 + (i / 5) * 112;
        bool own = i == tiles, on = i == shown;
        bool d = own ? Zone(x, y, 138, 104, A_SCREEN, S_SET_ACCENT) : Zone(x, y, 138, 104, A_ACCENT, i);
        RSel(dc, x, y, 138, 104, 16, on, d);
        if (own)
            AccentOwnTile(dc, x + 69, y + 38);
        else
            Disc(dc, x + 69, y + 38, 22, AccentColorOf(i, kVAccents, VTHEME_ACCENTS, s_skinAccent, s_cfg.accentRgb));
        if (on)
            Disc(dc, x + 69, y + 38, 28, CLR_INVALID, kText);
        const wchar_t* name = own ? L"Свой" : i == VTHEME_ACCENTS ? L"Как в теме" : kVAccents[i].name;
        T(dc, x + 69, y + 90, name, 15, d ? kInk : on ? kOrange : kText, 700, AL_MID, 130);
    }
}

// ---- Settings -> Screen -> Заставка (the Dusk mockup 07, the user 2026-12-11): after how many minutes, the picture,
// its dimming by day and at night (sliders), what shows; the clock's place picked on the picture made small (3 x 3).
enum { PICK_WHEEL, PICK_BAR, PICK_DIMDAY, PICK_DIMNIGHT, PICK_INKNIGHT };   // A_PICK: what the finger moves
enum { kDimX = 260, kDimW = 160, kThumbX = 524, kThumbY = 112 };

static void DimSlider(HDC dc, int y, const wchar_t* label, int pct, int what)
{
    T(dc, 40, y + 22, label, 17, kText, 400, AL_START, 210);
    int p = SaverDimPoint(pct, kDimW);
    Zone(kDimX - 14, y - 6, kDimW + 28, 44, A_PICK, what);
    R(dc, kDimX, y + 12, kDimW, 6, 3, kLine);
    R(dc, kDimX, y + 12, p, 6, 3, kOrange);
    Disc(dc, kDimX + p, y + 15, 11, kText);
    wchar_t s[8];
    _snwprintf(s, 8, L"%d %%", pct);
    T(dc, 484, y + 22, s, 14, kMuted, 700, AL_END);
}

static void SaverShowChip(HDC dc, int* x, const wchar_t* label, int bit)
{
    bool on = (s_cfg.saverShow & bit) != 0;
    int w = TextWidth(dc, label, 14, 700) + 44;
    bool d = Zone(*x, 340, w, 40, A_SAVERSHOW, bit);
    if (d)
        R(dc, *x, 340, w, 40, 20, kOrange);
    else if (on)
        RSoft(*x, 340, w, 40, 20);
    else
        R(dc, *x, 340, w, 40, 20, kPanel2);
    COLORREF fg = d ? kInk : on ? kOrange : kMuted;
    Ico(dc, on ? IC_STAR_F : IC_STAR, *x + 10, 351, 18, fg);
    T(dc, *x + 34, 366, label, 14, d ? kInk : on ? kText : kMuted, 700);
    *x += w + 10;
}

// A half of the picture made small (x from its left): the clock, the date over it cut at the half, its name below, the
// text dimmed as there.
static void SaverThumbHalf(HDC dc, const SaverLook& l, int x, const wchar_t* name, int inkPct)
{
    int saved = SaveDC(dc);
    IntersectClipRect(dc, kThumbX + x, kThumbY, kThumbX + x + kThumbW / 2, kThumbY + kThumbH);
    COLORREF text = SaverInk(kText, inkPct), muted = SaverInk(kMuted, inkPct);
    wchar_t s[48];
    Now(s, 8);
    int cx = kThumbX + l.x * kThumbW / 800;
    T(dc, cx, kThumbY + l.clockY * kThumbH / 480, s, 40, text, 700, l.align);
    if (s_cfg.saverShow & SAVER_SHOW_DATE) {
        SaverDate(s);
        T(dc, cx, kThumbY + l.dateY * kThumbH / 480, s, 9, muted, 400, l.align);
    }
    T(dc, kThumbX + x + kThumbW / 4, kThumbY + kThumbH - 8, name, 13, text, 700, AL_MID);
    RestoreDC(dc, saved);
}

static void SaverPlaces(HDC dc)   // the right card: the picture small, the clock on it, its 3 x 3 places
{
    Panel(dc, 508, 64, 276, 336, 20);
    T(dc, 528, 96, L"Положение часов", 16, kText, 700);
    SaverLook l;
    SaverLayout(s_cfg.saverPlace, s_cfg.saverShow, &l);
    if (SaverThumbMake()) {
        // the example in two (the user 2026-12-28): the left half as by day, the right as at night
        SaverThumbPut(kThumbX, kThumbY, s_cfg.saverDimDay, s_cfg.saverDimNight);
        SaverThumbHalf(dc, l, 0, L"день", 0);
        SaverThumbHalf(dc, l, kThumbW / 2, L"ночь", s_cfg.saverInkNight);
        R(dc, kThumbX + kThumbW / 2, kThumbY, 1, kThumbH, 0, kMuted);
    }
    for (int p = 0; p < kSaverPlaces; p++) {
        int c = p % 3, r = p / 3, w = kThumbW / 3, h = kThumbH / 3;
        bool on = p == s_cfg.saverPlace, d = Zone(kThumbX + c * w, kThumbY + r * h, w, h, A_SAVERPOS, p);
        int cx = kThumbX + kThumbW * (12 + 38 * c) / 100, cy = kThumbY + kThumbH * (14 + 36 * r) / 100;
        Disc(dc, cx, cy, on || d ? 9 : 6, on || d ? kOrange : kMuted);
    }
    T(dc, 646, 292, SaverPlaceName(s_cfg.saverPlace), 15, kOrange, 700, AL_MID, 240);
    T(dc, 646, 318, L"точка на картинке — место часов;", 12, kMuted, 400, AL_MID, 250);
    T(dc, 646, 336, L"погода и трек не закрываются", 12, kMuted, 400, AL_MID, 250);
}

static void ScrSetSaver(HDC dc)
{
    static const wchar_t* mins[5] = { L"Выкл", L"1", L"3", L"5", L"10" };
    if (s_phPrevSet) {   // back from the saver's pick: the photos' own folder again
        s_phPrevSet = false;
        s_phPickMode = false;
        PhotoOpenDir(s_phPrevDir);
    }
    Settings(dc, S_SET_SAVER, false);
    Panel(dc, 16, 64, 484, 336, 20);
    T(dc, 40, 103, L"Через, мин", 17, kText, 400);
    for (int i = 0; i < 5; i++)
        if (kSaverMins[i] == s_cfg.saverMin)
            s_seg[G_SAVER] = i;
    Seg(dc, 214, 74, 270, 44, mins, 5, G_SAVER, 14);
    // the picture: the theme's, one's own (a tap: the files, the example - the headlights - in Skin), or black with
    // the backlight off (the user 2026-12-01); its name (or the black's note) under the label
    const wchar_t* fn = wcsrchr(s_cfg.saverFile, L'\\');
    const wchar_t* sub = s_cfg.saverBg == 1 ? (fn ? fn + 1 : s_cfg.saverFile) : s_cfg.saverBg == 2 ? L"подсветка гаснет" : NULL;
    T(dc, 40, sub ? 152 : 161, L"Фон", 17, kText, 400);
    if (sub)
        T(dc, 40, 172, sub, 13, kMuted, 400, AL_START, 166);
    Button(dc, 214, 132, 84, 44, L"Тема", s_cfg.saverBg == 0 ? B_SEL : B_N, IC_NONE, 14, 0, A_SAVERBG, 0);
    Button(dc, 302, 132, 96, 44, L"Своя", s_cfg.saverBg == 1 ? B_SEL : B_N, IC_PHOTO, 14, 18, A_SAVERBG, 1);
    Button(dc, 402, 132, 82, 44, L"Чёрный", s_cfg.saverBg == 2 ? B_SEL : B_N, IC_NONE, 14, 0, A_SAVERBG, 2);
    DimSlider(dc, 186, L"Затемнение днём", s_cfg.saverDimDay, PICK_DIMDAY);
    DimSlider(dc, 230, L"Затемнение ночью", s_cfg.saverDimNight, PICK_DIMNIGHT);
    DimSlider(dc, 274, L"Текст и значки ночью", s_cfg.saverInkNight, PICK_INKNIGHT);
    T(dc, 40, 324, L"Показывать", 17, kText, 400);
    int x = 40;
    SaverShowChip(dc, &x, L"Дата", SAVER_SHOW_DATE);
    SaverShowChip(dc, &x, L"Погода", SAVER_SHOW_WEATHER);
    SaverShowChip(dc, &x, L"Трек", SAVER_SHOW_TRACK);
    SaverPlaces(dc);
}

// ---- Settings -> Theme -> «Свой» (the Dusk mockup 06d, the user 2026-12-11): the colour wheel (the hue round it, the
// saturation out), the brightness, what it will look like, the colour's #RRGGBB; «Готово» makes it the accent
// (screen.accent=-1, screen.accentrgb), «Отмена» goes back without it.
enum { kWheelCx = 185, kWheelCy = 230, kPickBarX = 372, kPickBarY = 114, kPickBarW = 380 };
static Hsv s_pickC;   // the colour on the wheel

static COLORREF HsvColor(const Hsv& c)
{
    unsigned long rgb = HsvRgb(&c);
    return RGB(rgb >> 16, rgb >> 8 & 255, rgb & 255);
}

// The finger on a control of these pages (A_PICK; a tap the same): its value follows it; done - the finger up
static void PickAt(int what, int x, int y, bool done)
{
    if (what == PICK_WHEEL)
        WheelAt(x - kWheelCx, y - kWheelCy, kWheelR, &s_pickC);
    else if (what == PICK_BAR)
        s_pickC.v = BarAt(x - kPickBarX, kPickBarW);
    else if (what == PICK_DIMDAY)
        s_cfg.saverDimDay = SaverDimAt(x - kDimX, kDimW);
    else if (what == PICK_DIMNIGHT)
        s_cfg.saverDimNight = SaverDimAt(x - kDimX, kDimW);
    else
        s_cfg.saverInkNight = SaverDimAt(x - kDimX, kDimW);
    if (done && what >= PICK_DIMDAY)
        SaveCfg();
    Redraw();
}

static void PickBar(HDC dc)   // the brightness: the colour from black to its brightest, the knob
{
    T(dc, kPickBarX, 102, L"Яркость", 15, kMuted, 700);
    Zone(kPickBarX - 20, 92, kPickBarW + 40, 50, A_PICK, PICK_BAR);
    for (int x = 0; x < kPickBarW; x += 4) {
        Hsv c = { s_pickC.h, s_pickC.s, BarAt(x + 2, kPickBarW) };
        Fill(dc, kPickBarX + x, kPickBarY, kPickBarX + (x + 4 < kPickBarW ? x + 4 : kPickBarW), kPickBarY + 16,
             HsvColor(c));
    }
    Disc(dc, kPickBarX + BarPoint(s_pickC.v, kPickBarW), kPickBarY + 8, 12, kText);
}

static void ScrSetAccent(HDC dc)
{
    static DWORD s_seen;
    if (s_seen != s_screenTick) {   // opened: from the accent now
        s_seen = s_screenTick;
        RgbHsv((unsigned long)GetRValue(kOrange) << 16 | GetGValue(kOrange) << 8 | GetBValue(kOrange), &s_pickC);
    }
    Settings(dc, S_SET_ACCENT);
    Zone(kWheelCx - kWheelR - 12, kWheelCy - kWheelR - 12, kWheelD + 24, kWheelD + 24, A_PICK, PICK_WHEEL);
    WheelPut(kWheelCx, kWheelCy);
    int dx, dy;
    WheelPoint(&s_pickC, kWheelR, &dx, &dy);
    Hsv top = { s_pickC.h, s_pickC.s, kValMax };   // (on the wheel: its colour at full brightness, as the wheel's)
    Disc(dc, kWheelCx + dx, kWheelCy + dy, 13, HsvColor(top), kText);
    PickBar(dc);
    COLORREF c = HsvColor(s_pickC);
    T(dc, kPickBarX, 172, L"Как будет выглядеть", 15, kMuted, 700);
    R(dc, kPickBarX, 184, 150, 44, 18, c);
    Ico(dc, IC_RADIO, kPickBarX + 16, 194, 24, kInk);
    T(dc, kPickBarX + 48, 212, L"Радио", 14, kInk, 700);
    T(dc, kPickBarX + 170, 216, L"101.2", 26, c, 700);
    R(dc, kPickBarX + 290, 192, 52, 28, 14, c);
    Disc(dc, kPickBarX + 328, 206, 10, kInk);
    Disc(dc, kPickBarX + 370, 206, 10, c);
    wchar_t hex[8];
    ColorHex(HsvRgb(&s_pickC), hex, 8);
    T(dc, kPickBarX, 270, hex, 20, kText, 700);
    T(dc, kPickBarX, 296, L"тяните точку по кругу; яркость — ползунком", 13, kMuted, 400, AL_START, 380);
    Button(dc, kPickBarX, 330, 180, 46, L"Отмена", B_N, IC_NONE, 16, 0, A_BACK);
    Button(dc, kPickBarX + 200, 330, 180, 46, L"Готово", B_PRI, IC_NONE, 16, 0, A_PICKDONE);
}

static void RadioCacheLoad(const wchar_t* k, const wchar_t* v);   // the tuner's last state, the stations' names
static int  RadioCacheText(wchar_t* out, int cap);

// "media,speed,-radio,u.fuel,...": the order, "-" hides; names not known now are skipped (and kept in homeRaw for
// when they come back), widgets not named go to the end. Again after the user widgets are scanned.
static void HomeGridApply();   // (vh_homegrid.inc: the places on the grid, again with the widgets known now)
static void HomeGridText();    // (... and home.grid made of them)

static bool PlugWgHiddenNew(int k);   // (vh_plugins.inc: declared hidden=1)

// Not named in home.widgets: hidden until asked for - the new built-in ones (0.6, 1.0, 1.4), an add-on's hidden=1
static bool WgNewHidden(int id)
{
    return id < WG_COUNT ? (kWgNew >> id & 1) != 0 : WgPlugOf(id) >= 0 && PlugWgHiddenNew(WgPlugOf(id));
}

static void HomeWidgetsLoad(const wchar_t* v)
{
    if (v != s_cfg.homeRaw) {
        wcsncpy(s_cfg.homeRaw, v, kHomeRaw - 1);
        s_cfg.homeRaw[kHomeRaw - 1] = 0;
    }
    int n = 0;
    bool seen[kWgMax] = { false };
    memset(s_cfg.homeHide, 0, sizeof(s_cfg.homeHide));
    while (*v) {
        while (*v == L' ' || *v == L',')
            v++;
        bool hide = *v == L'-';
        if (hide)
            v++;
        const wchar_t* e = v;
        while (*e && *e != L',' && *e != L' ')
            e++;
        for (int i = 0; i < WgCount(); i++)
            if (!seen[i] && (int)wcslen(WgKey(i)) == e - v && !wcsncmp(WgKey(i), v, e - v)) {
                seen[i] = true;
                s_cfg.homeOrder[n++] = i;
                s_cfg.homeHide[i] = hide;
            }
        v = e;
    }
    for (int i = 0; i < WgCount(); i++)
        if (!seen[i]) {
            s_cfg.homeOrder[n++] = i;
            s_cfg.homeHide[i] = WgNewHidden(i);
        }
    HomeGridApply();
}

// The order to save (the user 2026-11-03: the widgets' order lost after an update - an add-on's widget connects
// seconds after the start, a card's ones when the card is in; one saved meanwhile dropped it or put it last): the
// widgets known now in their order, and each of homeRaw's not found now (a card's "u.", an add-on's "p:") right after
// the one it followed there (none before it: first).
static bool WgKnown(const wchar_t* k, int len)
{
    for (int i = 0; i < WgCount(); i++)
        if ((int)wcslen(WgKey(i)) == len && !wcsncmp(WgKey(i), k, len))
            return true;
    return false;
}

static void HomeAbsentAfter(const wchar_t* after, int afterLen, wchar_t* out, int cap)   // homeRaw's absent ones
{                                                                                        // that followed "after"
    const wchar_t* v = s_cfg.homeRaw;
    const wchar_t* prev = NULL;   // the last known one seen in homeRaw
    int prevLen = 0;
    while (*v) {
        while (*v == L' ' || *v == L',')
            v++;
        const wchar_t* b = v;
        const wchar_t* k = *v == L'-' ? v + 1 : v;
        const wchar_t* e = k;
        while (*e && *e != L',' && *e != L' ')
            e++;
        int len = (int)(e - k);
        bool ours = len > 2 && (!wcsncmp(k, L"u.", 2) || !wcsncmp(k, L"p:", 2));
        if (WgKnown(k, len)) {
            prev = k;
            prevLen = len;
        } else if (ours && prevLen == afterLen && (!after || !wcsncmp(prev, after, afterLen)) &&
                   (int)(wcslen(out) + (e - b) + 2) < cap) {
            if (out[0])
                wcscat(out, L",");
            wcsncat(out, b, e - b);
        }
        v = e;
    }
}

static void HomeWidgetsText(wchar_t* out, int cap)
{
    out[0] = 0;
    HomeAbsentAfter(NULL, 0, out, cap);
    for (int i = 0; i < WgCount(); i++) {
        int id = s_cfg.homeOrder[i];
        wchar_t t[48];
        _snwprintf(t, 48, L"%s%s%s", out[0] ? L"," : L"", s_cfg.homeHide[id] ? L"-" : L"", WgKey(id));
        t[47] = 0;
        bool asNew = id >= WG_COUNT && s_cfg.homeHide[id] && WgNewHidden(id);   // (an add-on's dozens hidden as they
        if (!asNew && (int)(wcslen(out) + wcslen(t)) < cap)                     // came: not written, hidden again)
            wcscat(out, t);
        HomeAbsentAfter(WgKey(id), (int)wcslen(WgKey(id)), out, cap);
    }
    wcsncpy(s_cfg.homeRaw, out, kHomeRaw - 1);
    s_cfg.homeRaw[kHomeRaw - 1] = 0;
}

// One internet over the air (the user 2026-12-03): an ini of before - the Wi-Fi's switch tells which; the OBD adapter's
// Bluetooth leaves the Wi-Fi; the BT modem's mode keeps the Wi-Fi's radio off
static void CfgNetMode()
{
    s_cfg.netMode = NetModeForOwner(s_cfg.btOwner, s_cfg.netMode < 0 ? (s_cfg.wifiOn ? NM_WIFI : NM_PAN) : s_cfg.netMode);
    if (s_cfg.netMode == NM_PAN)
        s_cfg.wifiOn = false;
}

// Keys past the long chain below (VS2005: "blocks nested too deeply" at 128): true - taken
static bool CfgLoadMore(const wchar_t* k, const wchar_t* v)
{
    if (!wcscmp(k, L"video.wheelseek"))
        s_cfg.videoWheelSeek = CfgBool(v);
    else if (!wcscmp(k, L"screen.nightby"))
        s_cfg.nightBy = _wtoi(v) > 0 && _wtoi(v) < kNightBys ? _wtoi(v) : NB_SUN;
    else if (!wcscmp(k, L"sound.navivolfix"))
        s_cfg.naviVolFix = CfgBool(v);
    else if (!wcscmp(k, L"sound.navivol"))
        s_cfg.naviVol = _wtoi(v) < 0 ? 0 : _wtoi(v) > 10 ? 10 : _wtoi(v);
    else if (!wcscmp(k, L"screen.saver.inknight"))
        s_cfg.saverInkNight = SaverDimClamp(_wtoi(v));
    else if (!wcscmp(k, L"net.panseen"))
        s_cfg.panSeen = CfgBool(v);
    else
        return false;
    return true;
}

// The camera's lines and delay (the ini's chain is at the compiler's limit); false - not its
static bool RvcCfgLoad(const wchar_t* k, const wchar_t* v)
{
    int l = _wtoi(v);
    if (!wcscmp(k, L"rvc.lines"))
        s_cfg.rvcLines = l >= 0 && l < RVC_LINES_COUNT ? l : RVC_LINES_CLASSIC;
    else if (!wcscmp(k, L"rvc.delay"))
        s_cfg.rvcDelay = l >= 0 && l < CD_COUNT ? l : CD_AUTO;
    else if (!wcscmp(k, L"rvc.passes"))
        s_cfg.rvcPasses = l;
    else
        return false;
    return true;
}

static void LoadCfg()
{
    CfgDefaults();
    bool resave = false;   // a password written open by hand: sealed now
    wchar_t path[MAX_PATH];
    CfgPath(path);
    DWORD size;
    char* buf = ReadAll(path, &size);
    if (buf && !size) {   // (emptied by a power cut)
        free(buf);
        buf = NULL;
    }
    if (!buf) {   // (the power cut between SaveCfg's two steps: the new file is whole, under its first name)
        CfgTmpPath(path);
        buf = ReadAll(path, &size);
        VLog(buf ? L"настройки: VestaHome.ini нет - взят VestaHome.tmp" : L"настройки: VestaHome.ini нет - по умолчанию");
    }
    if (!buf) {
        CfgNetMode();
        return;
    }
    char* p = Utf8Text(buf);
    static wchar_t line[kHomeGrid + 32];   // (home.grid: the longest line)
    while (NextUtf8Line(&p, line, kHomeGrid + 32)) {
        wchar_t* eq = line[0] != L'#' ? wcschr(line, L'=') : NULL;
        if (!eq)
            continue;
        *eq = 0;
        wchar_t* k = line;
        wchar_t* v = eq + 1;
        Trim(k);
        Trim(v);
        if (CfgLoadMore(k, v))
            continue;
        if (!wcscmp(k, L"weather.provider")) {
            for (int i = 0; i < W_COUNT; i++) {
                wchar_t w[16];
                _snwprintf(w, 16, L"%S", kProvKey[i]);
                if (!_wcsicmp(v, w))
                    s_cfg.weatherProv = i;
            }
        } else if (!wcsncmp(k, L"weather.key.", 12)) {
            for (int i = 0; i < W_COUNT; i++) {
                wchar_t w[16];
                _snwprintf(w, 16, L"%S", kProvKey[i]);
                if (!_wcsicmp(k + 12, w)) {
                    wcsncpy(s_cfg.weatherKey[i], v, 63);
                    s_cfg.weatherKey[i][63] = 0;
                }
            }
        } else if (!wcscmp(k, L"weather.gps")) {
            s_cfg.weatherGps = CfgBool(v);
        } else if (!wcscmp(k, L"weather.main")) {
            s_cfg.weatherMain = WxMainKey(v);
        } else if (!wcscmp(k, L"bt.autoconnect")) {
            s_cfg.btAutoConnect = _wtoi(v);
        } else if (!wcscmp(k, L"bt.autoanswer")) {
            s_cfg.btAutoAnswer = _wtoi(v);
        } else if (!wcscmp(k, L"bt.pbauto")) {
            s_cfg.pbAuto = CfgBool(v);
        } else if (!wcscmp(k, L"bt.virtualdown")) {
            s_cfg.btVirtualDown = CfgBool(v);
        } else if (!wcscmp(k, L"bt.tones")) {   // the saved tone sequences, sealed (written open by hand: sealed next)
            wchar_t open[kToneSlots * kToneSlotLen + 4];
            if (!SecretIsSealed(v)) {
                ToneSlotsSplit(v, s_cfg.tones);
                resave = resave || v[0];
            } else if (SecretOpen(v, open, kToneSlots * kToneSlotLen + 4)) {
                ToneSlotsSplit(open, s_cfg.tones);
            } else {
                s_cfg.tonesLocked = true;
                wcsncpy(s_cfg.tonesSealed, v, 299);
                s_cfg.tonesSealed[299] = 0;
            }
        } else if (!wcscmp(k, L"wifi.coex")) {
            s_cfg.wifiCoex = CfgBool(v);
        } else if (!wcscmp(k, L"bt.name")) {
            wcsncpy(s_cfg.btName, v, 31);
            s_cfg.btName[31] = 0;
        } else if (!wcscmp(k, L"home.name")) {
            wcsncpy(s_cfg.homeName, v, 47);
            s_cfg.homeName[47] = 0;
        } else if (!wcscmp(k, L"home.lat")) {
            s_cfg.homeLat = wcstod(v, NULL);
        } else if (!wcscmp(k, L"home.lon")) {
            s_cfg.homeLon = wcstod(v, NULL);
        } else if (!wcscmp(k, L"gps.last.lat")) {
            s_cfg.lastLat = wcstod(v, NULL);
        } else if (!wcscmp(k, L"gps.last.lon")) {
            s_cfg.lastLon = wcstod(v, NULL);
        } else if (!wcscmp(k, L"gps.port")) {
            wcsncpy(s_cfg.gpsPort, v, 15);
            s_cfg.gpsPort[15] = 0;
        } else if (!wcscmp(k, L"gps.baud")) {
            s_cfg.gpsBaud = wcstoul(v, NULL, 10);
        } else if (!wcscmp(k, L"gps.time")) {
            s_cfg.gpsTime = CfgBool(v);
        } else if (!wcscmp(k, L"time.gpsguard")) {
            s_cfg.gpsGuard = CfgBool(v);
        } else if (!wcscmp(k, L"time.saved")) {
            s_cfg.timeSaved = _wtoi64(v);
        } else if (!wcscmp(k, L"time.tz")) {
            s_cfg.tzMin = _wtoi(v);
        } else if (!wcscmp(k, L"cam.alert")) {
            s_cfg.camAlert = CfgBool(v);
        } else if (!wcscmp(k, L"cam.sound")) {
            s_cfg.camSound = CfgBool(v);
        } else if (!wcscmp(k, L"cam.over")) {
            s_cfg.camOver = _wtoi(v);
            if (s_cfg.camOver >= 0)
                s_cfg.camOverBy = s_cfg.camOver;
        } else if (!wcscmp(k, L"cam.volume")) {
            s_cfg.camVol = _wtoi(v) < BEEP_QUIET || _wtoi(v) > BEEP_LOUD ? BEEP_MEDIUM : _wtoi(v);
        } else if (!wcscmp(k, L"cam.overby")) {
            s_cfg.camOverBy = _wtoi(v) < 0 ? 0 : _wtoi(v) > 99 ? 99 : _wtoi(v);
        } else if (!wcscmp(k, L"sound.beepdev")) {
            s_cfg.beepDev = _wtoi(v) < 0 ? 1 : _wtoi(v);   // AUTO was not heard over the radio
        } else if (!wcscmp(k, L"cam.distance")) {
            s_cfg.camDist = _wtoi(v);
        } else if (!wcscmp(k, L"cam.countries")) {   // (speedcamonline's cam.regions, cam.kinds: left, unread)
            s_cfg.camCountries = CamNavMask(v);
        } else if (!wcscmp(k, L"cam.types")) {
            s_cfg.camKinds = _wtoi(v) & CAMK_ALL;
        } else if (!wcscmp(k, L"cam.weekly")) {
            s_cfg.camWeekly = CfgBool(v);
        } else if (!wcscmp(k, L"cam.updated")) {
            s_cfg.camUpdated = _wtoi(v);
        } else if (!wcscmp(k, L"weather.yandex.day")) {
            s_cfg.yaDay = _wtoi(v);
        } else if (!wcscmp(k, L"weather.yandex.count")) {
            s_cfg.yaCount = _wtoi(v);
        } else if (!wcscmp(k, L"cam.file")) {
            wcsncpy(s_cfg.camFile, v, MAX_PATH - 1);
            s_cfg.camFile[MAX_PATH - 1] = 0;
        } else if (!wcscmp(k, L"audio.eq")) {
            swscanf(v, L"%d,%d,%d", &s_cfg.eq[0], &s_cfg.eq[1], &s_cfg.eq[2]);
            for (int i = 0; i < 3; i++)
                s_cfg.eq[i] = s_cfg.eq[i] < -6 ? -6 : s_cfg.eq[i] > 6 ? 6 : s_cfg.eq[i];
        } else if (!wcscmp(k, L"audio.balance")) {
            s_cfg.balance = _wtoi(v);
        } else if (!wcscmp(k, L"audio.fader")) {
            s_cfg.fader = _wtoi(v);
        } else if (!wcscmp(k, L"music.dir")) {
            wcsncpy(s_cfg.musicDir, v, MAX_PATH - 1);
            s_cfg.musicDir[MAX_PATH - 1] = 0;
        } else if (!wcscmp(k, L"music.file")) {
            wcsncpy(s_cfg.musicFile, v, MAX_PATH - 1);
            s_cfg.musicFile[MAX_PATH - 1] = 0;
        } else if (!wcscmp(k, L"music.pos")) {
            s_cfg.musicPos = _wtoi(v) > 0 ? _wtoi(v) : 0;
        } else if (!wcscmp(k, L"video.pos")) {
            s_cfg.videoPos = _wtoi(v) > 0 ? _wtoi(v) : 0;
        } else if (!wcscmp(k, L"music.tree")) {
            s_cfg.musicTree = CfgBool(v);
        } else if (!wcscmp(k, L"music.shuffle")) {
            s_cfg.shuffle = CfgBool(v);
        } else if (!wcscmp(k, L"music.repeat")) {
            s_cfg.repeat = _wtoi(v) & 3;   // (0 / 1 of the old switch: off / the folder)
        } else if (!wcscmp(k, L"video.dir")) {
            wcsncpy(s_cfg.videoDir, v, MAX_PATH - 1);
            s_cfg.videoDir[MAX_PATH - 1] = 0;
        } else if (!wcscmp(k, L"video.file")) {
            wcsncpy(s_cfg.videoFile, v, MAX_PATH - 1);
            s_cfg.videoFile[MAX_PATH - 1] = 0;
        } else if (!wcscmp(k, L"video.stretch")) {
            s_cfg.videoStretch = CfgBool(v);
        } else if (!wcscmp(k, L"video.moving")) {
            s_cfg.videoMoving = CfgBool(v);
        } else if (!wcscmp(k, L"gps.nmeaport")) {
            s_cfg.nmeaPort = CfgBool(v);
        } else if (!wcscmp(k, L"gps.nmeacom")) {
            int n = _wtoi(v);
            if (n >= kNmeaComMin && n <= kNmeaComMax)
                s_cfg.nmeaCom = n;
        } else if (!wcscmp(k, L"wifi.on")) {
            s_cfg.wifiOn = CfgBool(v);
        } else if (!wcscmp(k, L"ui.media")) {
            wcsncpy(s_cfg.uiMedia, v, 15);
            s_cfg.uiMedia[15] = 0;
        } else if (!wcscmp(k, L"ui.screen")) {
            wcsncpy(s_cfg.uiScreen, v, 15);
            s_cfg.uiScreen[15] = 0;
        } else if (!wcscmp(k, L"photo.dir")) {
            wcsncpy(s_cfg.photoDir, v, MAX_PATH - 1);
            s_cfg.photoDir[MAX_PATH - 1] = 0;
        } else if (!wcscmp(k, L"photo.file")) {
            wcsncpy(s_cfg.photoFile, v, MAX_PATH - 1);
            s_cfg.photoFile[MAX_PATH - 1] = 0;
        } else if (!wcscmp(k, L"photo.interval")) {
            s_cfg.photoInterval = _wtoi(v) < 2 ? 2 : _wtoi(v) > 60 ? 60 : _wtoi(v);
        } else if (!wcscmp(k, L"photo.fill")) {
            s_cfg.photoFill = CfgBool(v);
        } else if (!wcscmp(k, L"photo.slides")) {
            s_cfg.photoSlides = CfgBool(v);
        } else if (!wcscmp(k, L"photo.autorotate")) {
            s_cfg.photoAutoRot = CfgBool(v);
        } else if (!wcscmp(k, L"bt.last")) {
            wcsncpy(s_cfg.btLast, v, 17);
            s_cfg.btLast[17] = 0;
        } else if (!wcscmp(k, L"bt.owner")) {
            s_cfg.btOwner = !wcscmp(v, L"obd") ? BTO_OBD : BTO_PHONE;
        } else if (!wcscmp(k, L"bt.power")) {
            s_cfg.btPower = CfgBool(v);
        } else if (!wcscmp(k, L"phone.fav")) {
            wcsncpy(s_cfg.favs, v, 639);
            s_cfg.favs[639] = 0;
        } else if (!wcscmp(k, L"obd.addr")) {
            wcsncpy(s_obdAddr, v, 17);
            s_obdAddr[17] = 0;
        } else if (!wcscmp(k, L"obd.wifi")) {
            s_cfg.obdWifi = CfgBool(v);
        } else if (!wcscmp(k, L"obd.wifiaddr") && v[0]) {
            wcsncpy(s_cfg.obdWifiAddr, v, 23);
            s_cfg.obdWifiAddr[23] = 0;
        } else if (!wcscmp(k, L"ui.source")) {
            wcsncpy(s_cfg.uiSource, v, 7);
            s_cfg.uiSource[7] = 0;
        } else if (!wcscmp(k, L"home.widgets")) {
            HomeWidgetsLoad(v);
        } else if (!wcscmp(k, L"home.grid")) {
            wcsncpy(s_cfg.homeGrid, v, kHomeGrid - 1);
            s_cfg.homeGrid[kHomeGrid - 1] = 0;
            HomeGridApply();
        } else if (!wcscmp(k, L"screen.theme")) {
            s_cfg.themeMode = _wtoi(v) % 3;
        } else if (!wcscmp(k, L"screen.light")) {
            s_cfg.lightMode = _wtoi(v) % 3;
        } else if (!wcscmp(k, L"car.odo")) {
            s_cfg.odoKm = wcstod(v, NULL);
        } else if (!wcscmp(k, L"car.service.km")) {
            s_cfg.svcKm = wcstod(v, NULL);
        } else if (!wcscmp(k, L"car.service.date")) {
            s_cfg.svcYmd = _wtoi(v);
        } else if (!wcscmp(k, L"car.service.7000")) {
            s_cfg.svcEvery = ServiceEveryOf(s_cfg.svcEvery, CfgBool(v));   // (the old switch: 7000)
        } else if (!wcscmp(k, L"car.service.every")) {
            s_cfg.svcEvery = ServiceEveryOf(_wtoi(v), false);
        } else if (!wcscmp(k, L"car.tank")) {
            s_cfg.tank = _wtoi(v) < 20 ? 20 : _wtoi(v) > 120 ? 120 : _wtoi(v);
        } else if (!wcscmp(k, L"car.sensors")) {   // "0,2,10"
            const wchar_t* q = v;
            for (int i = 0; i < 3; i++) {
                s_cfg.carSens[i] = *q ? _wtoi(q) : -1;
                if (s_cfg.carSens[i] < -1 || s_cfg.carSens[i] >= 64)
                    s_cfg.carSens[i] = -1;
                q = wcschr(q, L',');
                q = q ? q + 1 : L"";
            }
        } else if (!wcscmp(k, L"time.12h")) {
            s_cfg.time12 = CfgBool(v);
        } else if (!wcscmp(k, L"sound.startmax")) {
            s_cfg.startMax = _wtoi(v) < 0 ? 0 : _wtoi(v) > 30 ? 30 : _wtoi(v);
        } else if (!wcscmp(k, L"sound.loud") || !wcscmp(k, L"sound.volalgo")) {   // (one branch: C1061, too many)
            (k[6] == 'l' ? s_cfg.loud : s_cfg.volAlgo) = CfgBool(v);
        } else if (!wcscmp(k, L"sound.navimix")) {
            s_cfg.naviMix = CfgBool(v);
        } else if (!wcscmp(k, L"sound.keyvol")) {
            s_cfg.keyVol = _wtoi(v) < -1 ? -1 : _wtoi(v) > 30 ? 30 : _wtoi(v);
        } else if (!wcscmp(k, L"screen.saverfile") && v[0]) {
            wcsncpy(s_cfg.saverFile, v, MAX_PATH - 1);
        } else if (!wcscmp(k, L"screen.saverbg")) {
            s_cfg.saverBg = _wtoi(v) == 1 || _wtoi(v) == 2 ? _wtoi(v) : 0;
        } else if (!wcscmp(k, L"screen.accent")) {
            s_cfg.accent = AccentPick(_wtoi(v), kVAccents, VTHEME_ACCENTS);
        } else if (!wcscmp(k, L"screen.accentrgb")) {
            s_cfg.accentRgb = ColorParse(v);
        } else if (!wcscmp(k, L"screen.bar")) {
            s_cfg.barLeft = _wtoi(v) == 1;

        } else if (!wcscmp(k, L"screen.saver.dimday")) {
            s_cfg.saverDimDay = SaverDimClamp(_wtoi(v));
        } else if (!wcscmp(k, L"screen.saver.dimnight")) {
            s_cfg.saverDimNight = SaverDimClamp(_wtoi(v));
        } else if (!wcscmp(k, L"screen.saver.clock")) {
            s_cfg.saverPlace = SaverPlaceClamp(_wtoi(v));
        } else if (!wcscmp(k, L"screen.saver.show")) {
            s_cfg.saverShow = SaverShowClamp(_wtoi(v));
        } else if (!wcscmp(k, L"screen.skin")) {
            wcsncpy(s_cfg.theme, v, kThemeName - 1);
        } else if (!wcscmp(k, L"screen.saver")) {
            s_cfg.saverMin = _wtoi(v) < 0 ? 0 : _wtoi(v) > 60 ? 60 : _wtoi(v);
        } else if (!wcscmp(k, L"wifi.ap.auto")) {
            s_cfg.wifiApAuto = CfgBool(v);
        } else if (!wcscmp(k, L"wifi.ap.aa")) {
            s_cfg.wifiApAa = CfgBool(v);
        } else if (!wcscmp(k, L"net.op")) {
            s_cfg.netOp = _wtoi(v);
        } else if (!wcscmp(k, L"net.apn")) {
            wcsncpy(s_cfg.netApn, v, 63);
        } else if (!wcscmp(k, L"net.user")) {
            wcsncpy(s_cfg.netUser, v, 31);
        } else if (!wcscmp(k, L"net.pass")) {
            wcsncpy(s_cfg.netPass, v, 31);
        } else if (!wcscmp(k, L"net.auto")) {
            s_cfg.netAuto = CfgBool(v);
        } else if (!wcscmp(k, L"net.mode")) {
            s_cfg.netMode = !wcscmp(v, L"pan") ? NM_PAN : NM_WIFI;
        } else if (!wcscmp(k, L"net.phoneusb")) {
            s_cfg.phoneUsb = CfgBool(v);
        } else if (!wcscmp(k, L"net.phoneany")) {
            s_cfg.phoneAny = CfgBool(v);
        } else if (!wcscmp(k, L"wifi.ap.ssid") && v[0]) {
            wcsncpy(s_cfg.wifiApSsid, v, 32);
        } else if (!wcscmp(k, L"wifi.ap.pass") && wcslen(v) >= 8) {
            wcsncpy(s_cfg.wifiApPass, v, 63);
        } else if (!wcscmp(k, L"rvc.invert")) {
            s_cfg.rvcInvert = CfgBool(v);
        } else if (!wcscmp(k, L"eq.mode")) {
            s_cfg.eqMode = _wtoi(v) == 1;
        } else if (!wcscmp(k, L"eq.fine") || !wcscmp(k, L"eq.coarse")) {
            char a[120];
            int g[EQ_BANDS];
            WideCharToMultiByte(CP_ACP, 0, v, -1, a, sizeof(a), NULL, NULL);
            if (k[3] == L'f' && EqGainsParse(a, g))
                memcpy(s_cfg.eqFine, g, sizeof(g));
            else if (k[3] == L'c')
                sscanf(a, "%d,%d,%d", &s_cfg.eqCoarse[0], &s_cfg.eqCoarse[1], &s_cfg.eqCoarse[2]);
        } else if (RvcCfgLoad(k, v)) {
        } else if (!wcsncmp(k, L"radio.c", 7) || !wcscmp(k, L"radio.names")) {
            RadioCacheLoad(k, v);
        } else if (!wcscmp(k, L"radio.url")) {
            wcsncpy(s_cfg.radioUrl, v, 399);
            s_cfg.radioUrl[399] = 0;
        } else if (!wcscmp(k, L"radio.list")) {
            s_cfg.radioList = _wtoi(v);
        } else if (!wcscmp(k, L"radio.station")) {
            wcsncpy(s_cfg.radioStation, v, 63);
            s_cfg.radioStation[63] = 0;
        } else if (!wcscmp(k, L"wifi.net") && s_cfg.wifiCount < kWifiKnown) {   // name|sealed password
            wchar_t* bar = wcschr(v, L'|');
            if (bar && bar > v) {
                *bar = 0;
                int i = s_cfg.wifiCount++;
                wcsncpy(s_cfg.wifiSsid[i], v, 32);
                s_cfg.wifiSsid[i][32] = 0;
                const wchar_t* pass = bar + 1;
                if (!SecretIsSealed(pass)) {   // written open by hand: taken, sealed at the next save
                    wcsncpy(s_cfg.wifiPass[i], pass, 63);
                    s_cfg.wifiPass[i][63] = 0;
                    if (pass[0])
                        resave = true;
                } else if (!SecretOpen(pass, s_cfg.wifiPass[i], 64)) {
                    s_cfg.wifiLocked[i] = true;
                    wcsncpy(s_cfg.wifiSealed[i], pass, 299);
                    s_cfg.wifiSealed[i][299] = 0;
                    VLog(L"wifi: пароль сети %s пока не расшифрован (ждёт ID машины от MCU или другое ГУ)",
                         s_cfg.wifiSsid[i]);
                }
            }
        }
    }
    free(buf);
    CfgNetMode();
    if (resave)
        SaveCfg();
    // the old default next to the exe: the file moves into the speedcam folder, the setting with it
    if (!_wcsicmp(s_cfg.camFile, L"speedcam.txt")) {
        wchar_t from[MAX_PATH], dir[MAX_PATH], to[MAX_PATH];
        _snwprintf(from, MAX_PATH, L"%sspeedcam.txt", s_dir);
        _snwprintf(dir, MAX_PATH, L"%s%s", s_dir, kCamFolder);
        _snwprintf(to, MAX_PATH, L"%s%s", s_dir, kCamDefault);
        CreateDirectory(dir, NULL);
        if (GetFileAttributes(to) == 0xFFFFFFFF)
            MoveFile(from, to);
        wcscpy(s_cfg.camFile, kCamDefault);
        SaveCfg();
    }
}

// Written whole through a temporary file, like apps.txt.
static void SaveCfg()
{
    static wchar_t homeWg[kHomeRaw];
    wchar_t countries[16];
    HomeWidgetsText(homeWg, kHomeRaw);
    HomeGridText();
    CamNavList(s_cfg.camCountries, countries, 16);
    enum { kCfgText = 16000 };   // (home.widgets and home.grid: up to 3600 of it)
    static wchar_t text[kCfgText];
    int n = _snwprintf(text, kCfgText,
        L"# VestaHome settings (changed from its screens; the file is rewritten whole).\r\n"
        L"weather.provider=%S\r\nweather.key.owm=%s\r\nweather.key.yandex=%s\r\n"
        L"# Yandex requests made that day (its free tariff: 30 a day)\r\nweather.yandex.day=%d\r\nweather.yandex.count=%d\r\n"
        L"weather.gps=%d\r\n# weather.main: the weather widget's big number - net (the internet's) or car (outside, CAN)\r\n"
        L"weather.main=%s\r\nhome.name=%s\r\nhome.lat=%.5f\r\nhome.lon=%.5f\r\n"
        L"# gps.last: the last place the GPS told (written when 2 km away), used till the next fix\r\n"
        L"gps.last.lat=%.5f\r\ngps.last.lon=%.5f\r\n"
        L"# bt.name: the unit's name seen by phones (VestaStub sets it at the boot, before Bluetooth starts)\r\n"
        L"bt.name=%s\r\nbt.autoconnect=%d\r\nbt.autoanswer=%d\r\n"
        L"# bt.pbauto: the kept phone book and call log pulled anew at each connect (0: only by \"Обновить\")\r\nbt.pbauto=%d\r\n"
        L"# gps.baud: 0 = leave the port's speed as the shell set it\r\n"
        L"gps.port=%s\r\ngps.baud=%u\r\ngps.time=%d\r\n"
        L"# time.tz: local time = UTC + minutes (180 = Moscow)\r\ntime.tz=%d\r\n"
        L"# cam.file: the camera file (iGO or Navitel), a relative path is from the VestaHome folder;\r\n"
        L"# downloads go to speedcam\\speedcam.txt\r\n"
        L"# cam.over: the beep only above the camera's limit + this many km/h; -1 = always\r\n"
        L"cam.alert=%d\r\ncam.sound=%d\r\ncam.over=%d\r\ncam.overby=%d\r\ncam.volume=%d\r\nsound.beepdev=%d\r\ncam.distance=%d\r\ncam.file=%s\r\n"
        L"# cam.countries, cam.types: the camera base downloaded (openSpeedcam): RU,BY,UA,KZ; the kinds kept, a sum:\r\n"
        L"# 1 static, 2 red-light, 4 mobile ambushes\r\n"
        L"cam.countries=%s\r\ncam.types=%d\r\ncam.weekly=%d\r\ncam.updated=%d\r\n"
        L"# audio: equalizer low,mid,high -6..6; balance/fader -8..8 (sent to the MCU when changed)\r\n"
        L"audio.eq=%d,%d,%d\r\naudio.balance=%d\r\naudio.fader=%d\r\n"
        L"# music.tree: the playlist is music.dir with all its subfolders (music.file a path inside it);\r\n"
        L"# music.repeat: 0 off, 1 the folder, 2 the track, 3 everything (the next folder at the end);\r\n"
        L"# music.pos: the place in music.file, s (the next start goes on from it)\r\n"
        L"music.dir=%s\r\nmusic.file=%s\r\nmusic.pos=%d\r\nmusic.shuffle=%d\r\nmusic.repeat=%d\r\nmusic.tree=%d\r\n"
        L"# video.moving: the video also while the car moves (0: paused);\r\n"
        L"# video.wheelseek: the wheel's up / down in a video, BoomboxCE's too: 1 - 10 s, 0 - the next / previous one\r\n"
        L"video.dir=%s\r\nvideo.file=%s\r\nvideo.pos=%d\r\nvideo.stretch=%d\r\nvideo.moving=%d\r\nvideo.wheelseek=%d\r\nradio.station=%s\r\n"
        L"# rvc.invert: the rear view camera's trajectory mirrored (the camera: always VestaHome's)\r\n"
        L"rvc.invert=%d\r\nwifi.on=%d\r\n"
        L"# gps.nmeaport: a COM port for the navigators - only the NMEA of the GPS stream (Settings -> Car);\r\n"
        L"# gps.nmeacom: its number, 5..9\r\ngps.nmeaport=%d\r\ngps.nmeacom=%d\r\n"
        L"# screen.saver: the clock after this many minutes untouched (0 = never)\r\n"
        L"screen.saver=%d\r\n"
        L"# sound.startmax: the volume at the start no louder than this (0 = no cap); sound.keyvol: navigation / keys\r\n"
        L"sound.startmax=%d\r\nsound.keyvol=%d\r\n"
        L"time.12h=%d\r\n"
        L"# car.sensors: the car widget's three lines (Settings of the widget), -1 none\r\ncar.sensors=%d,%d,%d\r\n"
        L"# car.tank: the fuel tank, L (the range: OBD's fuel level)\r\ncar.tank=%d\r\n"
        L"# screen.theme / screen.light: our colours and maps / the unit's backlight: 0 by sunrise and sunset (GPS, else\r\n"
        L"# home, else 7:00-20:00), 1 day, 2 night\r\n"
        L"screen.theme=%d\r\nscreen.light=%d\r\n"
        L"# home.widgets: the main screen's widgets in their order, \"-\" before a hidden one\r\n"
        L"home.widgets=%s\r\n"
        L"# ui.screen / ui.source: the screen and what played when last seen - both come back at the start\r\n"
        L"ui.screen=%s\r\nui.source=%s\r\nui.media=%s\r\n"
        L"# bt.last: the phone connected last (its address): connected again at the start when the source was BT\r\n"
        L"bt.last=%s\r\n"
        L"# bt.owner: Bluetooth's one device, phone or obd (the OBD adapter: connected at the start, the phone let go)\r\n"
        L"bt.owner=%s\r\n"
        L"# bt.power: Bluetooth on (1) or off (0) - Settings -> Bluetooth, put back at the start\r\nbt.power=%d\r\n"
        L"# phone.fav: the phone's favourites, name|number; each\r\nphone.fav=%s\r\n"
        L"# obd.addr: the OBD-II Bluetooth adapter (ELM327; Settings -> Bluetooth -> OBD)\r\n"
        L"obd.addr=%s\r\n"
        L"# obd.wifi: the OBD-II adapter on Wi-Fi (1; the unit in its network) at obd.wifiaddr (Settings -> Car)\r\n"
        L"obd.wifi=%d\r\nobd.wifiaddr=%s\r\n"
        L"# photo.*: the photos' folder, the slide show's seconds, fill the screen, the slide show on opening, EXIF turn\r\n"
        L"photo.dir=%s\r\nphoto.file=%s\r\nphoto.interval=%d\r\nphoto.fill=%d\r\nphoto.slides=%d\r\nphoto.autorotate=%d\r\n"
        L"# wifi.ap.*: the unit's own access point for a phone with its hotspot on 5 GHz (auto: when no known network)\r\n"
        L"# wifi.ap.aa: up when wireless Android Auto asks for it (VestaAuto), down a minute after the phone is gone\r\n"
        L"wifi.ap.ssid=%s\r\nwifi.ap.pass=%s\r\nwifi.ap.auto=%d\r\nwifi.ap.aa=%d\r\n"
        L"# net.*: the USB modem (Settings -> Network): the operator (0 by the SIM, then the presets, then own), APN,\r\n"
        L"# login, password; net.auto: dial when it is in; net.phoneusb: the phone by cable (Android Auto, modem); net.phoneany: any maker's\r\n"
        L"net.op=%d\r\nnet.apn=%s\r\nnet.user=%s\r\nnet.pass=%s\r\nnet.auto=%d\r\nnet.phoneusb=%d\r\nnet.phoneany=%d\r\n"
        L"# sound.loud: the MCU's loudness; sound.volalgo: the MCU's volume algorithm (the shell's balance screen); sound.navimix: Navitel's voice over\r\n"
        L"# the radio (IsNaviSourceCouldIn held while it runs)\r\nsound.loud=%d\r\nsound.volalgo=%d\r\nsound.navimix=%d\r\n",
        kProvKey[s_cfg.weatherProv], s_cfg.weatherKey[W_OWM], s_cfg.weatherKey[W_YANDEX], s_cfg.yaDay, s_cfg.yaCount,
        s_cfg.weatherGps, WxMainName(s_cfg.weatherMain), s_cfg.homeName, s_cfg.homeLat, s_cfg.homeLon, s_cfg.lastLat, s_cfg.lastLon, s_cfg.btName, s_cfg.btAutoConnect, s_cfg.btAutoAnswer, s_cfg.pbAuto,
        s_cfg.gpsPort, (unsigned)s_cfg.gpsBaud, s_cfg.gpsTime, s_cfg.tzMin, s_cfg.camAlert, s_cfg.camSound,
        s_cfg.camOver, s_cfg.camOverBy, s_cfg.camVol, s_cfg.beepDev, s_cfg.camDist, s_cfg.camFile, countries, s_cfg.camKinds, s_cfg.camWeekly, s_cfg.camUpdated,
        s_cfg.eq[0], s_cfg.eq[1], s_cfg.eq[2], s_cfg.balance, s_cfg.fader, s_cfg.musicDir, s_cfg.musicFile,
        s_cfg.musicPos, s_cfg.shuffle, s_cfg.repeat, s_cfg.musicTree, s_cfg.videoDir, s_cfg.videoFile, s_cfg.videoPos, s_cfg.videoStretch, s_cfg.videoMoving, s_cfg.videoWheelSeek,
        s_cfg.radioStation, s_cfg.rvcInvert, s_cfg.wifiOn, s_cfg.nmeaPort, s_cfg.nmeaCom, s_cfg.saverMin, s_cfg.startMax, s_cfg.keyVol, s_cfg.time12, s_cfg.carSens[0], s_cfg.carSens[1], s_cfg.carSens[2], s_cfg.tank, s_cfg.themeMode, s_cfg.lightMode, homeWg, s_cfg.uiScreen, s_cfg.uiSource, s_cfg.uiMedia, s_cfg.btLast,
        s_cfg.btOwner == BTO_OBD ? L"obd" : L"phone", s_cfg.btPower ? 1 : 0, s_cfg.favs, s_obdAddr, s_cfg.obdWifi ? 1 : 0, s_cfg.obdWifiAddr, s_cfg.photoDir, s_cfg.photoFile, s_cfg.photoInterval, s_cfg.photoFill,
        s_cfg.photoSlides, s_cfg.photoAutoRot,
        s_cfg.wifiApSsid, s_cfg.wifiApPass, s_cfg.wifiApAuto, s_cfg.wifiApAa ? 1 : 0, s_cfg.netOp, s_cfg.netApn, s_cfg.netUser,
        s_cfg.netPass, s_cfg.netAuto, s_cfg.phoneUsb, s_cfg.phoneAny, s_cfg.loud, s_cfg.volAlgo, s_cfg.naviMix);
    if (n < 0)
        return;
    n += RadioCacheText(text + n, kCfgText - n);
    {
        int k = _snwprintf(text + n, kCfgText - n, L"# screen.accent: the accent colour, a Lada Vesta paint code (Settings -> "
                           L"General -> Theme; 0 = the theme's own)\r\nscreen.accent=%d\r\n"
                           L"# screen.skin: the theme, a folder in VHContent\\Skin with its user_skin.ini (empty - the "
                           L"standard; shown from the next start)\r\nscreen.skin=%s\r\n"
                           L"# screen.saverbg: the saver's background, 0 the mosaic (the accent's light), 1 its own picture "
                           L"(screen.saverfile: PNG / JPG / BMP, fitted to the screen), 2 black with the backlight off\r\n"
                           L"screen.saverbg=%d\r\nscreen.saverfile=%s\r\n"
                           L"# radio.list / radio.url: the internet radio's list (0 radio.txt, 1 radio_fav.txt, 2 the "
                           L"catalogue, 3 radio_recent.txt) and its station's address\r\nradio.list=%d\r\nradio.url=%s\r\n",
                           AccentCodeOf(s_cfg.accent, kVAccents, VTHEME_ACCENTS), s_cfg.theme, s_cfg.saverBg, s_cfg.saverFile, s_cfg.radioList, s_cfg.radioUrl);
        n += k > 0 ? k : 0;
    }
    {   // (the Dusk mockup's settings, 2026-12-11)
        wchar_t rgb[8] = L"";
        if (s_cfg.accentRgb >= 0)
            _snwprintf(rgb, 8, L"%06lX", s_cfg.accentRgb);
        int k = _snwprintf(text + n, kCfgText - n, L"# screen.accentrgb: the accent of one's own, RRGGBB (screen.accent=-1; "
                           L"picked on the colour wheel)\r\nscreen.accentrgb=%s\r\n"
                           L"# screen.bar: the main screen's bar, 0 at the bottom, 1 on the left\r\nscreen.bar=%d\r\n"
                           L"# screen.saver.*: the picture dimmed by day / at night, the text and icons at night, "
                           L"%% (0..90); the clock's place, column "
                           L"+ 3 * row (4 the middle); shown: 1 the date, 2 the weather, 4 the track (added up)\r\n"
                           L"screen.saver.dimday=%d\r\nscreen.saver.dimnight=%d\r\n"
                           L"screen.saver.inknight=%d\r\nscreen.saver.clock=%d\r\n"
                           L"screen.saver.show=%d\r\n", rgb, s_cfg.barLeft ? 1 : 0, s_cfg.saverDimDay,
                           s_cfg.saverDimNight, s_cfg.saverInkNight, s_cfg.saverPlace, s_cfg.saverShow);
        n += k > 0 ? k : 0;
    }
    {
        int k = _snwprintf(text + n, kCfgText - n, L"# home.grid: the main screen's widgets on its 6 x 4 grid, "
                           L"key@page.column.row.WIDTHxHEIGHT (from 0; arranged by holding a finger on the main screen)\r\n"
                           L"home.grid=%s\r\n", s_cfg.homeGrid);
        n += k > 0 ? k : 0;
    }
    {
        int k = _snwprintf(text + n, kCfgText - n, L"# screen.nightby: day and night's \"Авто\" by 0 the sun, 1 the side "
                           L"lights, 2 the low beam (the CAN module's; no data - the sun)\r\nscreen.nightby=%d\r\n"
                           L"# sound.navivolfix, sound.navivol: the navigator's voice volume fixed (1), 0..10 "
                           L"(SendRadioNaviVol)\r\nsound.navivolfix=%d\r\nsound.navivol=%d\r\n", s_cfg.nightBy,
                           s_cfg.naviVolFix ? 1 : 0, s_cfg.naviVol);
        n += k > 0 ? k : 0;
    }
    {
        int k = _snwprintf(text + n, kCfgText - n, L"# car.odo: the odometer, km (typed in the trip widget's settings, then "
                           L"counted on; -1 not typed);\r\n# car.service.*: the last service (ТО): its km, its date "
                           L"yyyymmdd, the interval, km\r\ncar.odo=%.1f\r\ncar.service.km=%.0f\r\n"
                           L"car.service.date=%d\r\ncar.service.every=%d\r\n", s_cfg.odoKm, s_cfg.svcKm, s_cfg.svcYmd,
                           ServiceEveryOf(s_cfg.svcEvery, false));
        n += k > 0 ? k : 0;
    }
    {
        int k = _snwprintf(text + n, kCfgText - n, L"# bt.virtualdown: Android's virtual call \"10000000\" (an app took the "
                           L"car's microphone: Alice - WhatsApp's, Telegram's calls too) put down (0: a call as any)\r\n"
                           L"bt.virtualdown=%d\r\n", s_cfg.btVirtualDown ? 1 : 0);
        n += k > 0 ? k : 0;
        k = _snwprintf(text + n, kCfgText - n, L"# wifi.coex: the Wi-Fi driver's coexistence with Bluetooth, CoexEnable "
                       L"(Diagnostics; 1 as the firmware, 0 - the driver reloaded without it at each start)\r\n"
                       L"wifi.coex=%d\r\n", s_cfg.wifiCoex ? 1 : 0);
        n += k > 0 ? k : 0;
        k = _snwprintf(text + n, kCfgText - n, L"# net.mode: the internet over the air, wifi or pan (the BT modem: the "
                       L"Wi-Fi's radio kept off; Settings -> Network); net.panseen: the BT modem was online once\r\n"
                       L"net.mode=%s\r\nnet.panseen=%d\r\n", s_cfg.netMode == NM_PAN ? L"pan" : L"wifi", s_cfg.panSeen ? 1 : 0);
        n += k > 0 ? k : 0;
        k = _snwprintf(text + n, kCfgText - n, L"# time.gpsguard: GPS moves the clock 10 min at most (a false or jammed "
                       L"GPS; after the start: not before time.saved, 30 days after it at most, 2 min steady);\r\n"
                       L"# time.saved: the clock last seen right (s since 1601, local; every 10 min): the start "
                       L"raises the clock to it\r\ntime.gpsguard=%d\r\ntime.saved=%I64d\r\n", s_cfg.gpsGuard ? 1 : 0,
                       s_cfg.timeSaved);
        n += k > 0 ? k : 0;
        k = _snwprintf(text + n, kCfgText - n, L"# rvc.lines: the camera's guide lines - 0 classic, 1 as the stock shell, "
                       L"2 modern, 3 modern with the wheels' tracks, 4 the trajectory only, 5 none\r\nrvc.lines=%d\r\n"
                       L"# rvc.delay: the camera a moment late (a lever that passes R) - 0 by itself, 1 no, 2 1 s, 3 2 s; "
                       L"rvc.passes: the last reverses, by itself\r\nrvc.delay=%d\r\nrvc.passes=%d\r\n", s_cfg.rvcLines,
                       s_cfg.rvcDelay, s_cfg.rvcPasses);
        n += k > 0 ? k : 0;
        char fine[120];
        EqGainsText(s_cfg.eqFine, fine, sizeof(fine));
        k = _snwprintf(text + n, kCfgText - n, L"# eq.mode: 0 the stock equalizer (coarse, 3 bands), 1 ours (fine, 10 bands); "
                       L"eq.fine: its gains in tenths of a dB, 31 Hz ... 16 kHz; eq.coarse: the stock bands kept\r\n"
                       L"eq.mode=%d\r\neq.fine=%S\r\neq.coarse=%d,%d,%d\r\n", s_cfg.eqMode, fine, s_cfg.eqCoarse[0],
                       s_cfg.eqCoarse[1], s_cfg.eqCoarse[2]);
        n += k > 0 ? k : 0;
    }
    if (s_cfg.wifiCount) {
        int k = _snwprintf(text + n, kCfgText - n,
                           L"# wifi.net: a known Wi-Fi network, name|password sealed with this unit's key\r\n");
        n += k > 0 ? k : 0;
    }
    {   // the saved tone sequences: never written open (a bank's PIN may be among them)
        wchar_t open[kToneSlots * kToneSlotLen + 4], sealed[300];
        ToneSlotsJoin(s_cfg.tones, open, kToneSlots * kToneSlotLen + 4);
        bool any = wcscmp(open, L"||") != 0;
        if (s_cfg.tonesLocked)
            wcscpy(sealed, s_cfg.tonesSealed);
        if ((s_cfg.tonesLocked || (any && SecretSeal(open, sealed, 300))) && n < 11500) {
            int k = _snwprintf(text + n, kCfgText - n, L"# bt.tones: the keypad in a call - the saved tone sequences, "
                               L"sealed with this unit's key\r\nbt.tones=%s\r\n", sealed);
            n += k > 0 ? k : 0;
        }
    }
    for (int i = 0; i < s_cfg.wifiCount && n < 11500; i++) {
        wchar_t sealed[300];
        if (s_cfg.wifiLocked[i])
            wcscpy(sealed, s_cfg.wifiSealed[i]);
        else if (!SecretSeal(s_cfg.wifiPass[i], sealed, 300))
            continue;   // never written open
        int k = _snwprintf(text + n, kCfgText - n, L"wifi.net=%s|%s\r\n", s_cfg.wifiSsid[i], sealed);
        n += k > 0 ? k : 0;
    }
    text[n < kCfgText ? n : kCfgText - 1] = 0;
    static char out[36000];
    int len = WideCharToMultiByte(CP_UTF8, 0, text, -1, out, sizeof(out), NULL, NULL);
    wchar_t path[MAX_PATH], tmp[MAX_PATH];
    CfgPath(path);
    CfgTmpPath(tmp);
    HANDLE h = CreateFile(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    DWORD w;
    bool ok = len > 1 && WriteFile(h, out, len - 1, &w, NULL) && w == (DWORD)len - 1 && FlushFileBuffers(h);
    CloseHandle(h);
    if (ok) {   // (on the disk before the old one goes: the ignition off is a power cut)
        DeleteFile(path);
        MoveFile(tmp, path);
    } else {
        DeleteFile(tmp);
    }
}

static int BtOwner()
{
    return s_cfg.btOwner;
}

static const wchar_t* BtLastAddr()
{
    return s_cfg.btLast;
}

// Favourites (the user 2026-10-22, in place of the demo tab): a star on a contact's card; kept in the ini
// (phone.fav = "name|number;" each), so they dial before the book is pulled.
enum { kFavMax = 16 };

static int FavCount(wchar_t names[][48], wchar_t nums[][24])   // the entries, up to kFavMax
{
    int n = 0;
    const wchar_t* p = s_cfg.favs;
    while (*p && n < kFavMax) {
        const wchar_t* bar = wcschr(p, L'|');
        const wchar_t* end = wcschr(p, L';');
        if (!end)
            end = p + wcslen(p);
        if (bar && bar < end) {
            int ln = bar - p < 47 ? bar - p : 47, lu = end - bar - 1 < 23 ? end - bar - 1 : 23;
            if (names) {
                wcsncpy(names[n], p, ln);
                names[n][ln] = 0;
                wcsncpy(nums[n], bar + 1, lu);
                nums[n][lu] = 0;
            }
            n++;
        }
        p = *end ? end + 1 : end;
    }
    return n;
}

static int FavFind(const wchar_t* num)
{
    wchar_t names[kFavMax][48], nums[kFavMax][24];
    int n = FavCount(names, nums);
    for (int i = 0; i < n; i++)
        if (!wcscmp(nums[i], num))
            return i;
    return -1;
}

static void FavToggle(const wchar_t* name, const wchar_t* num)
{
    wchar_t names[kFavMax][48], nums[kFavMax][24];
    int n = FavCount(names, nums), at = -1;
    for (int i = 0; i < n; i++)
        if (!wcscmp(nums[i], num))
            at = i;
    s_cfg.favs[0] = 0;
    for (int i = 0; i < n; i++)
        if (i != at) {
            wchar_t e[80];
            _snwprintf(e, 80, L"%s|%s;", names[i], nums[i]);
            e[79] = 0;
            wcscat(s_cfg.favs, e);
        }
    if (at < 0 && n < kFavMax) {
        wchar_t nm[48], e[80];
        wcsncpy(nm, name, 47);
        nm[47] = 0;
        for (wchar_t* c = nm; *c; c++)   // (the separators)
            if (*c == L'|' || *c == L';')
                *c = L' ';
        _snwprintf(e, 80, L"%s|%s;", nm, num);
        e[79] = 0;
        if (wcslen(s_cfg.favs) + wcslen(e) < 639)
            wcscat(s_cfg.favs, e);
    }
    SaveCfg();
}

static int s_favPage;

static int FavPages()   // pages of two columns of four rows (kRowStep), from y 116
{
    wchar_t names[kFavMax][48], nums[kFavMax][24];
    int n = FavCount(names, nums);
    return n > 0 ? (n + 7) / 8 : 1;
}

static void ScrFavs(HDC dc)
{
    Frame(dc, L"Телефон · Избранное");
    PhoneTabs(dc, S_FAVS);
    wchar_t names[kFavMax][48], nums[kFavMax][24];
    int n = FavCount(names, nums), pages = FavPages();
    if (!n) {
        EmptyList(dc, 24, 150, 752, L"Избранных нет", L"Звёздочка в карточке контакта добавляет его сюда");
        return;
    }
    s_favPage = s_favPage >= pages ? pages - 1 : s_favPage;
    for (int k = 0, i = s_favPage * 8; k < 8 && i < n; k++, i++)
        ListRow(dc, 16 + k / 4 * 388, 116 + k % 4 * kRowStep, 380, kRowH, names[i][0] ? names[i] : nums[i],
                NULL, L_N, IC_STAR_F, names[i][0] ? nums[i] : NULL, NULL, A_FAVDIAL, i, kOrange);
    ListPages(dc, s_favPage, pages, 68, 40);
}

static const wchar_t* BtUnitName()
{
    return s_cfg.btName[0] ? s_cfg.btName : L"VESTA";
}

// ---- the weather's request (weather.cpp) with the settings; Yandex's daily budget kept in the ini.
// Yandex "weather for smart home": 30 requests a day, 1000 a month (the user's tariff, 2026-10-15); 30 x 31 = 930,
// so the daily limit keeps the monthly one. Used up: Open-Meteo until the next day.
enum { kYaPerDay = 30 };

// One of today's Yandex requests, counted in the ini (a restart doesn't reset it); false = today's are used up,
// or the clock is not set yet (it resets on boot until GPS sets it: the count's day is unknown).
static bool YaTake()
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    if (t.wYear < 2025)
        return false;
    int day = t.wYear * 10000 + t.wMonth * 100 + t.wDay;
    if (s_cfg.yaDay != day) {
        s_cfg.yaDay = day;
        s_cfg.yaCount = 0;
    }
    if (s_cfg.yaCount >= kYaPerDay)
        return false;
    s_cfg.yaCount++;
    SaveCfg();
    return true;
}

static void WeatherRefresh()
{
    if (WxBusy())
        return;
    WxConfig c;
    c.prov = s_cfg.weatherProv;
    if (c.prov == W_YANDEX && s_cfg.weatherKey[W_YANDEX][0] && !YaTake()) {
        VLog(L"погода: запросы Яндекса на сегодня кончились (%d из %d) или часы не выставлены — Open-Meteo",
             s_cfg.yaCount, kYaPerDay);
        c.prov = W_OMETEO;
    }
    wcscpy(c.key, s_cfg.weatherKey[c.prov]);
    c.useGps = s_cfg.weatherGps;
    c.homeLat = s_cfg.homeLat;
    c.homeLon = s_cfg.homeLon;
    wcscpy(c.homeName, s_cfg.homeName);
    WxRefresh(&c);
}
