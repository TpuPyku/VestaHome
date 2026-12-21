// test_weather.cpp - weather.cpp through weather.h, the network made up (test_weather.bat): what each provider is
// asked, what the widget then shows, weather.dat written and read.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "vhttp.h"
#include "placepick.h"
#include "weather.h"

static int s_failed, s_checks;
static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

// ---- the shell's and VestaCore's, made up
void VLog(const wchar_t*, ...) {}

struct Reply { int r, status; const char* body; };
static Reply  s_replies[4];
static int    s_nReplies, s_asked;
static char   s_askedHost[4][64], s_path[4][300], s_hdr[4][120];
static bool   s_https[4];
static HANDLE s_hold;   // set: HttpGet waits for it (a request kept running)

int HttpGet(const char* host, bool https, const char* path, unsigned char** body, int* bodyLen, int* status,
            const char*, char*, int, const HttpExtra* extra)
{
    if (s_hold)
        WaitForSingleObject(s_hold, 5000);
    int i = s_asked < 4 ? s_asked : 3;
    s_asked++;
    strcpy(s_askedHost[i], host);
    strcpy(s_path[i], path);
    strcpy(s_hdr[i], extra && extra->headers ? extra->headers : "");
    s_https[i] = https;
    Reply rp = i < s_nReplies ? s_replies[i] : s_replies[s_nReplies - 1];
    *status = rp.status;
    *body = NULL;
    if (rp.r == NET_OK && rp.body) {
        *bodyLen = (int)strlen(rp.body);
        *body = (unsigned char*)malloc(*bodyLen + 1);
        strcpy((char*)*body, rp.body);
    }
    return rp.r;
}

static int    s_hereSrc = PLACE_NONE;
static double s_hereLat, s_hereLon;
static DWORD  s_hereAge;
static int Here(DWORD freshMs, double* lat, double* lon)
{
    s_hereAge = freshMs;
    if (s_hereSrc != PLACE_NONE)
        *lat = s_hereLat, *lon = s_hereLon;
    return s_hereSrc;
}

// ---- helpers
static HWND s_win;
enum { kMsg = WM_APP + 7 };

static void Script(int n, const Reply* r)
{
    memcpy(s_replies, r, n * sizeof(Reply));
    s_nReplies = n;
    s_asked = 0;
    memset(s_askedHost, 0, sizeof(s_askedHost));
}

static bool Done()   // the request's end: not busy, its message posted
{
    for (int i = 0; i < 500 && WxBusy(); i++)
        Sleep(10);
    MSG m;
    bool told = false;
    for (int i = 0; i < 100 && !told; i++) {
        told = PeekMessage(&m, s_win, kMsg, kMsg, PM_REMOVE) != 0;
        if (!told)
            Sleep(5);
    }
    return !WxBusy() && told;
}

static WxConfig Cfg(int prov, const wchar_t* key, bool gps, double lat, double lon, const wchar_t* name)
{
    WxConfig c;
    memset(&c, 0, sizeof(c));
    c.prov = prov;
    wcscpy(c.key, key);
    c.useGps = gps;
    c.homeLat = lat;
    c.homeLon = lon;
    wcscpy(c.homeName, name);
    return c;
}

static wchar_t s_dir[MAX_PATH], s_dat[MAX_PATH];

static void FileClear()   // (read-only too: a mutant's CreateFile may leave it so)
{
    SetFileAttributes(s_dat, FILE_ATTRIBUTE_NORMAL);
    DeleteFile(s_dat);
}

static void FileWrite(const wchar_t* text)
{
    char u[1024];
    WideCharToMultiByte(CP_UTF8, 0, text, -1, u, sizeof(u), NULL, NULL);
    FileClear();
    FILE* f = _wfopen(s_dat, L"wb");
    if (!f)
        return;
    fputs(u, f);
    fclose(f);
}

static void FileRead(char* out, int cap)
{
    out[0] = 0;
    FILE* f = _wfopen(s_dat, L"rb");
    if (!f)
        return;
    int n = (int)fread(out, 1, cap - 1, f);
    out[n] = 0;
    fclose(f);
}

static int Today()
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    return t.wYear * 10000 + t.wMonth * 100 + t.wDay;
}

static const wchar_t kOmW[] =
    L"{\"latitude\":55.75,\"current_units\":{\"temperature_2m\":\"C\",\"weather_code\":\"wmo\"},"
    L"\"current\":{\"time\":\"2026-12-11T14:00\",\"temperature_2m\":-5.6,\"weather_code\":3,\"wind_speed_10m\":2.4},"
    L"\"daily_units\":{\"time\":\"iso8601\"},"
    L"\"daily\":{\"time\":[\"2026-12-11\",\"2026-12-12\"],\"weather_code\":[3,71],\"temperature_2m_max\":[-4.6,-2.2],"
    L"\"temperature_2m_min\":[-9.4,-6.0],\"sunrise\":[\"2026-12-11T08:55\",\"2026-12-12T08:56\"],"
    L"\"sunset\":[\"2026-12-11T15:57\",\"2026-12-12T15:58\"]}}";

static const wchar_t kOwmW[] =
    L"{\"weather\":[{\"id\":601,\"main\":\"Snow\",\"description\":\"снег\"}],\"main\":{\"temp\":-1.4,\"temp_max\":0.6,"
    L"\"temp_min\":-3.5},\"wind\":{\"speed\":4.6},\"sys\":{\"sunrise\":1765432800,\"sunset\":1765461600},"
    L"\"timezone\":10800,\"name\":\"Тольятти\"}";

static const wchar_t kYaW[] =
    L"{\"fact\":{\"temp\":-7,\"wind_speed\":3.5,\"condition\":\"light-snow\"},\"forecasts\":[{\"date\":\"2026-12-11\","
    L"\"sunrise\":\"08:41\",\"sunset\":\"16:02\",\"parts\":{\"day_short\":{\"temp\":-5,\"temp_min\":-11,"
    L"\"condition\":\"overcast\"}}},{\"date\":\"2026-12-12\",\"sunrise\":\"08:42\",\"sunset\":\"16:02\","
    L"\"parts\":{\"day_short\":{\"temp\":-3,\"temp_min\":-8,\"condition\":\"snow\"}}}]}";

// (VL15 2026-12-21: "day and night of the day before" - the days begin with yesterday; now at 2026-12-11)
static const wchar_t kOmPastW[] =
    L"{\"current\":{\"time\":\"2026-12-11T00:30\",\"temperature_2m\":-5.6,\"weather_code\":3,\"wind_speed_10m\":2.4},"
    L"\"daily\":{\"time\":[\"2026-12-10\",\"2026-12-11\"],\"weather_code\":[71,3],\"temperature_2m_max\":[1.2,-4.6],"
    L"\"temperature_2m_min\":[-1.0,-9.4],\"sunrise\":[\"2026-12-10T08:54\",\"2026-12-11T08:55\"],"
    L"\"sunset\":[\"2026-12-10T15:57\",\"2026-12-11T15:57\"]}}";

static char kOm[1024], kOmPast[1024], kOwm[1024], kYa[1024];

// In a process of its own (the week is written with the first weather only): Yandex's week into weather.dat
static int YaWeek()
{
    wcscat(s_dir, L"vh_test_weather_ya\\");
    CreateDirectory(s_dir, NULL);
    _snwprintf(s_dat, MAX_PATH, L"%sweather.dat", s_dir);
    FileClear();
    WxInit(s_win, kMsg, s_dir, Here);
    Reply r[1] = { { NET_OK, 200, kYa } };
    Script(1, r);
    WxConfig c = Cfg(W_YANDEX, L"k", false, 53.5, 49.4, L"");
    WxRefresh(&c);
    Done();
    char text[600], want[300];
    FileRead(text, sizeof(text));
    WideCharToMultiByte(CP_UTF8, 0, L"\r\n20261211\t2\t-5\t-11\t8:41\t16:02\tпасмурно\r\n"
                        L"20261212\t4\t-3\t-8\t8:42\t16:02\tснег\r\n", -1, want, sizeof(want), NULL, NULL);
    const char* week = strstr(text, "\r\n");
    Check(week && !strcmp(week, want), "Yandex: its days in weather.dat, in order, only they");
    FileClear();
    RemoveDirectory(s_dir);
    printf("Yandex's week: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

static int Child(const char* arg)   // this program again with arg: its exit code
{
    wchar_t cmd[MAX_PATH + 16];
    GetModuleFileName(NULL, cmd, MAX_PATH);
    _snwprintf(cmd + wcslen(cmd), 16, L" %S", arg);
    STARTUPINFO si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi;
    if (!CreateProcess(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
        return -1;
    WaitForSingleObject(pi.hProcess, 30000);
    DWORD code = (DWORD)-1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return (int)code;
}

int main(int argc, char** argv)
{
    WideCharToMultiByte(CP_UTF8, 0, kOmW, -1, kOm, sizeof(kOm), NULL, NULL);
    WideCharToMultiByte(CP_UTF8, 0, kOmPastW, -1, kOmPast, sizeof(kOmPast), NULL, NULL);
    WideCharToMultiByte(CP_UTF8, 0, kOwmW, -1, kOwm, sizeof(kOwm), NULL, NULL);
    WideCharToMultiByte(CP_UTF8, 0, kYaW, -1, kYa, sizeof(kYa), NULL, NULL);
    s_win = CreateWindow(L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
    GetTempPath(MAX_PATH, s_dir);
    if (argc > 1 && !strcmp(argv[1], "ya"))
        return YaWeek();
    wcscat(s_dir, L"vh_test_weather\\");
    CreateDirectory(s_dir, NULL);
    _snwprintf(s_dat, MAX_PATH, L"%sweather.dat", s_dir);
    FileClear();
    WxInit(s_win, kMsg, s_dir, Here);
    Weather w;

    {   // nothing yet
        WxLoad();
        WxGet(&w);
        Check(w.ok == 0 && !w.have, "no file: no weather");
    }
    {   // the file of another day: today's from its week
        wchar_t text[400];
        int t = Today();
        _snwprintf(text, 400, L"20200101\t1\t2\t3\t4\t0\t0\t12:00\t8:00\t16:00\tясно\tДом\r\n"
                   L"%d\t4\t-2\t-8\t8:51\t15:59\tснег\r\n", t);
        FileWrite(text);
        WxLoad();
        WxGet(&w);
        Check(w.ok == 1 && w.have, "another day's file with today in its week: shown");
        Check(w.kind == WX_SNOW && w.temp == -2 && w.tmax == -2 && w.tmin == -8 && w.wind == 0,
              "today's from the week: its picture, max as the temperature, min, no wind");
        Check(!wcscmp(w.desc, L"снег") && !wcscmp(w.rise, L"8:51") && !wcscmp(w.set, L"15:59"),
              "today's from the week: its text, sunrise, sunset");
        Check(w.at.wHour == 0 && w.at.wMinute == 0 && w.at.wYear * 10000 + w.at.wMonth * 100 + w.at.wDay == t,
              "today's from the week: today's midnight");
        Check(!wcscmp(w.place, L"Дом"), "today's from the week: the last weather's place kept");
    }
    {   // today's file: its last weather as it was
        wchar_t text[400];
        _snwprintf(text, 400, L"%d\t-4\t-1\t-9\t3\t1\t2\t9:41\t8:40\t16:01\tмалооблачно\tТольятти\r\n", Today());
        FileWrite(text);
        WxLoad();
        WxGet(&w);
        Check(w.ok == 1 && w.have && w.tick == 0, "today's file: shown, asked again soon");
        Check(w.temp == -4 && w.tmax == -1 && w.tmin == -9 && w.wind == 3 && w.kind == WX_PART && w.prov == W_YANDEX,
              "today's file: its numbers and provider");
        Check(w.at.wHour == 9 && w.at.wMinute == 41 && w.at.wYear * 10000 + w.at.wMonth * 100 + w.at.wDay == Today(),
              "today's file: its date and time");
        Check(!wcscmp(w.desc, L"малооблачно") && !wcscmp(w.place, L"Тольятти") && !wcscmp(w.rise, L"8:40"),
              "today's file: its texts");
    }
    {   // Open-Meteo by the home point, the first host silent: the second asked
        FileClear();
        Reply r[2] = { { NET_TIMEOUT, 0, NULL }, { NET_OK, 200, kOm } };
        Script(2, r);
        WxConfig c = Cfg(W_OMETEO, L"", false, 53.5123, 49.4187, L"Дом");
        Check(WxRefresh(&c), "a request started");
        Check(Done(), "it ended and told the window");
        Check(s_asked == 2 && !strcmp(s_askedHost[0], "api.open-meteo.com") &&
              !strcmp(s_askedHost[1], "historical-forecast-api.open-meteo.com") && !s_https[1],
              "Open-Meteo: the second host after the first's failure, over HTTP");
        static const char kPath[] = "/v1/forecast?latitude=53.512&longitude=49.419&current=";
        Check(!strncmp(s_path[1], kPath, sizeof(kPath) - 1),
              "Open-Meteo: the home point in the path");
        WxGet(&w);
        Check(w.ok == 1 && w.have && w.prov == W_OMETEO && w.tick != 0, "Open-Meteo: data");
        Check(w.temp == -6 && w.wind == 2 && w.kind == WX_CLOUD && !wcscmp(w.desc, L"пасмурно"),
              "Open-Meteo: now: rounded, wind, picture, text");
        Check(w.tmax == -5 && w.tmin == -9 && !wcscmp(w.rise, L"8:55") && !wcscmp(w.set, L"15:57"),
              "Open-Meteo: today's max, min, sun");
        Check(!wcscmp(w.place, L"Дом"), "the home point: its name as the place");
        char text[600], want[300];
        FileRead(text, sizeof(text));
        _snprintf(want, sizeof(want), "%d\t-6\t-5\t-9\t2\t2\t0\t%d:%02d\t8:55\t15:57\t", Today(), w.at.wHour,
                  w.at.wMinute);
        Check(!strncmp(text, want, strlen(want)), "weather.dat: the last weather's line");
        Check(strstr(text, "\r\n20261211\t2\t-5\t-9\t8:55\t15:57\t") != NULL &&
              strstr(text, "\r\n20261212\t4\t-2\t-6\t8:56\t15:58\t") != NULL, "weather.dat: the week's days");
        Check(!(GetFileAttributes(s_dat) & FILE_ATTRIBUTE_READONLY), "weather.dat: an ordinary file (written again)");
        Reply r2[1] = { { NET_OK, 200, kOm } };   // the host that answered is asked first next time
        Script(1, r2);
        WxRefresh(&c);
        Done();
        Check(s_asked == 1 && !strcmp(s_askedHost[0], "historical-forecast-api.open-meteo.com"),
              "Open-Meteo: the host that answered last asked first");
    }
    {   // Open-Meteo's days from the day before: day and night of the current weather's day
        FileClear();
        Reply r[1] = { { NET_OK, 200, kOmPast } };
        Script(1, r);
        WxConfig c = Cfg(W_OMETEO, L"", false, 53.5123, 49.4187, L"Дом");
        WxRefresh(&c);
        Done();
        WxGet(&w);
        Check(w.ok == 1 && w.tmax == -5 && w.tmin == -9 && !wcscmp(w.rise, L"8:55") && !wcscmp(w.set, L"15:57"),
              "Open-Meteo: the days from yesterday - today's max, min, sun");
    }
    {   // by GPS
        s_hereSrc = PLACE_GPS, s_hereLat = 55.1, s_hereLon = 37.2;
        Reply r[1] = { { NET_OK, 200, kOm } };
        Script(1, r);
        WxConfig c = Cfg(W_OMETEO, L"", true, 53.5, 49.4, L"Дом");
        WxRefresh(&c);
        Done();
        Check(s_hereAge == 600000, "GPS: a fix of the last 10 minutes asked for");
        Check(strstr(s_path[0], "latitude=55.100&longitude=37.200") != NULL, "GPS: its place in the path");
        WxGet(&w);
        Check(!wcscmp(w.place, L"по GPS"), "GPS: the place shown as such");
        s_hereSrc = PLACE_HOME;   // only the home point known: as without GPS
        Script(1, r);
        WxRefresh(&c);
        Done();
        Check(strstr(s_path[0], "latitude=53.500&longitude=49.400") != NULL, "GPS on, no place: the home point");
        WxGet(&w);
        Check(!wcscmp(w.place, L"Дом"), "GPS on, no place: the home's name");
        s_hereSrc = PLACE_NONE;
    }
    {   // no place: nothing asked, the error shown, the old data kept
        Reply r[1] = { { NET_OK, 200, kOm } };
        Script(1, r);
        WxConfig c = Cfg(W_OMETEO, L"", false, 0, 0, L"");
        WxRefresh(&c);
        Done();
        WxGet(&w);
        Check(s_asked == 0, "no place: nothing asked");
        Check(w.ok == -1 && w.have && w.temp == -6 && !wcscmp(w.err, L"нет места: GPS или домашняя точка"),
              "no place: the error, the old weather kept");
    }
    {   // OpenWeatherMap
        Reply r[1] = { { NET_OK, 200, kOwm } };
        Script(1, r);
        WxConfig c = Cfg(W_OWM, L"", false, 53.5, 49.4, L"Дом");
        WxRefresh(&c);
        Done();
        WxGet(&w);
        Check(s_asked == 0 && w.ok == -1 && !wcscmp(w.err, L"нужен ключ API OpenWeatherMap"), "OWM: no key");
        c = Cfg(W_OWM, L"abc123", false, 53.5, 49.4, L"");
        Script(1, r);
        WxRefresh(&c);
        Done();
        WxGet(&w);
        Check(!strcmp(s_askedHost[0], "api.openweathermap.org") && !s_https[0] &&
              !strcmp(s_path[0], "/data/2.5/weather?lat=53.500&lon=49.400&units=metric&lang=ru&appid=abc123"),
              "OWM: its request");
        Check(w.ok == 1 && w.prov == W_OWM && w.temp == -1 && w.tmax == 1 && w.tmin == -3 && w.wind == 5 &&
              w.kind == WX_SNOW, "OWM: its numbers");
        Check(!wcscmp(w.desc, L"снег") && !wcscmp(w.place, L"Тольятти") && !wcscmp(w.rise, L"9:00") &&
              !wcscmp(w.set, L"17:00"), "OWM: its texts, the sun in the place's time");
    }
    {   // OpenWeatherMap's condition codes: their pictures
        static const int ids[][2] = { { 200, WX_STORM }, { 299, WX_STORM }, { 300, WX_RAIN }, { 531, WX_RAIN },
                                      { 600, WX_SNOW }, { 699, WX_SNOW }, { 700, WX_FOG }, { 799, WX_FOG },
                                      { 800, WX_SUN }, { 801, WX_PART }, { 802, WX_PART }, { 803, WX_CLOUD },
                                      { 804, WX_CLOUD }, { 199, WX_RAIN } };
        WxConfig c = Cfg(W_OWM, L"abc", false, 53.5, 49.4, L"");
        bool all = true;
        for (int i = 0; i < (int)(sizeof(ids) / sizeof(ids[0])); i++) {
            static char body[200];
            _snprintf(body, sizeof(body), "{\"weather\":[{\"id\":%d}],\"main\":{\"temp\":1}}", ids[i][0]);
            Reply r[1] = { { NET_OK, 200, body } };
            Script(1, r);
            WxRefresh(&c);
            Done();
            WxGet(&w);
            if (w.kind != ids[i][1]) {
                all = false;
                printf("  OWM id %d: kind %d, not %d\n", ids[i][0], w.kind, ids[i][1]);
            }
        }
        Check(all, "OWM: each condition group its picture");
    }
    {   // Yandex
        Reply r[1] = { { NET_OK, 200, kYa } };
        Script(1, r);
        WxConfig c = Cfg(W_YANDEX, L"", false, 53.5, 49.4, L"Дом");
        WxRefresh(&c);
        Done();
        WxGet(&w);
        Check(s_asked == 0 && w.ok == -1 && !wcscmp(w.err, L"нужен ключ Яндекс Погоды"), "Yandex: no key");
        c = Cfg(W_YANDEX, L"k-1", false, 53.5, 49.4, L"Дом");
        Script(1, r);
        WxRefresh(&c);
        Done();
        WxGet(&w);
        Check(!strcmp(s_askedHost[0], "api.weather.yandex.ru") && s_https[0] &&
              !strcmp(s_hdr[0], "X-Yandex-Weather-Key: k-1\r\n") &&
              !strcmp(s_path[0], "/v2/forecast?lat=53.500&lon=49.400&limit=7&hours=false&extra=false"),
              "Yandex: its request over HTTPS with the key's header");
        Check(w.ok == 1 && w.prov == W_YANDEX && w.temp == -7 && w.wind == 4 && w.kind == WX_SNOW &&
              !wcscmp(w.desc, L"небольшой снег"), "Yandex: now");
        Check(w.tmax == -5 && w.tmin == -11 && !wcscmp(w.rise, L"8:41") && !wcscmp(w.set, L"16:02") &&
              !wcscmp(w.place, L"Дом"), "Yandex: today's max, min, sun, the home's name");
    }
    {   // failures: the server's answer, the network's
        Reply r[1] = { { NET_OK, 503, NULL } };
        Script(1, r);
        WxConfig c = Cfg(W_OWM, L"abc", false, 53.5, 49.4, L"");
        WxRefresh(&c);
        Done();
        WxGet(&w);
        Check(w.ok == -1 && !wcscmp(w.err, L"api.openweathermap.org: ответ 503") && w.prov == W_YANDEX,
              "an answer not 200: its status, the old data kept");
        Reply r2[1] = { { NET_DNS, 0, NULL } };
        Script(1, r2);
        WxRefresh(&c);
        Done();
        WxGet(&w);
        Check(!wcscmp(w.err, L"api.openweathermap.org: нет сети (DNS)"), "a network error: its text");
    }
    {   // one request at a time
        s_hold = CreateEvent(NULL, TRUE, FALSE, NULL);
        Reply r[1] = { { NET_OK, 200, kOwm } };
        Script(1, r);
        WxConfig c = Cfg(W_OWM, L"abc", false, 53.5, 49.4, L"");
        DWORD before = GetTickCount();
        Check(WxRefresh(&c), "the first request started");
        DWORD tried = WxLastTry();
        Check(WxBusy() && tried - before < 1000, "busy, its try's tick kept");
        Check(!WxRefresh(&c), "a second while it runs: refused");
        SetEvent(s_hold);
        Done();
        Check(s_asked == 1 && !WxBusy() && WxLastTry() == tried, "one asked; not busy after");
        CloseHandle(s_hold);
        s_hold = NULL;
    }
    Check(Child("ya") == 0, "Yandex's week (its own process)");
    FileClear();
    RemoveDirectory(s_dir);
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
