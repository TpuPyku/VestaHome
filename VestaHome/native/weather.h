// weather.h - VestaHome: the weather (weather.cpp): Open-Meteo, OpenWeatherMap or Yandex, asked on a thread of
// its own, kept in weather.dat (the last weather and the week). The shell gives the settings with each request.
#pragma once
#include <windows.h>

enum { W_OMETEO, W_OWM, W_YANDEX, W_COUNT };   // the providers (VestaHome.ini weather.provider)
enum { WX_SUN, WX_PART, WX_CLOUD, WX_RAIN, WX_SNOW, WX_STORM, WX_FOG };
struct Weather {
    int     ok;                    // 1 data, 0 none yet, -1 the last try failed (old data may stay)
    bool    have;                  // the values below are from some successful fetch
    int     temp, tmax, tmin, wind, kind;
    wchar_t desc[48], place[48], err[80], rise[8], set[8];
    SYSTEMTIME at;                 // local time of the fetch
    DWORD   tick;
    int     prov;                  // W_*: where the data came from (Open-Meteo: its credit, CC BY 4.0)
};

struct WxConfig {             // a request's settings (the shell's: VestaHome.ini), copied by WxRefresh
    int     prov;             // W_*: the source asked
    wchar_t key[64];          // its API key (Open-Meteo: none)
    bool    useGps;           // the place where the car is (WxInit's here), else the home point
    double  homeLat, homeLon; // the home point, both 0: not set
    wchar_t homeName[48];     // its name: the place shown with it
};

// Where the unit is (placepick.h PLACE_*): a fix newer than freshMs, else the last place, else the home point
typedef int (*WxHereFn)(DWORD freshMs, double* lat, double* lon);

// Once, before the rest: a request done posts msg to notify; weather.dat in dir (with its trailing backslash)
void  WxInit(HWND notify, UINT msg, const wchar_t* dir, WxHereFn here);
void  WxLoad();                         // at the start: weather.dat read (today's weather, else today's from the week)
bool  WxRefresh(const WxConfig* c);     // a request started on its thread; false: one is running already
void  WxGet(Weather* w);                // the weather now
bool  WxBusy();                         // a request is running
DWORD WxLastTry();                      // tick of the last request started
