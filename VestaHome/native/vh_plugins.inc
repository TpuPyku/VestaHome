// vh_plugins.inc - part of home.cpp (included there, in order): add-ons (docs/plugin-api.md, API 1). An add-on is
// a program of its own: VestaHome starts the ones in VHContent\VHPlugins\<Name>\<Name>.exe (not switched off - the file
// "disabled" in its folder), it says hello by WM_COPYDATA ("VHAP": one command a message, "verb\tkey=value..."
// in UTF-16) and declares widgets and screens; VestaHome draws them in its own style and sends the taps back.
// VestaHome stays free: whatever an add-on does lives in its own program (the user's decision, 2026-10-26).
// Done: hello / bye, widgets (through the user widgets' list; pictures in shared memory), described screens and
// screens of the add-on's own window, the add-ons page (its button in the bottom bar, plugpage.h), the data subscriptions (gps, car, media,
// night), notify, open, media; "Settings -> General -> Add-ons". Not yet: volume (no way to it but the knob).
enum { TIMER_PLUGDRAW = 49, kPlugDrawMs = 40 };   // (its rows' frame: PlugDrawDue)

// (the protocol's send and fields: VestaCore vhap.h)
#include "plugvol.h"   // the volumes add-ons start from
#include "plugwg.h"    // an add-on widget's fields and drawing numbers (API 3)
// (api 2: type=text; 3: the widgets' cells=, kind= gauge / chart, short=, hidden=, widget.del; 7: btn=)
enum { kPlugMax = 8, kPlugScreens = 4, kPlugItems = 36, kPlugWidgets = 96, kPlugRows = 6, kPlugApi = 7 };

struct PlugItem { wchar_t id[24], type[12], label[48], sub[128], value[48], options[64], link[24]; bool secret; };
// (sub: 127 characters - a trouble code's meaning, VestaTrip; cut in its row, whole in the full text's window)
struct PlugScreen { wchar_t id[24], title[48], icon[16]; bool nav, own; int cols, page; HWND win; int n;
                    PlugItem it[kPlugItems]; };   // page: the one it was left on (plugscr.h)
// An add-on's widget (4): key "p:<add-on>.<id>"; its size in cells (cw x ch, API 3; 0 - by the old size=: wide,
// big), the kind (plugwg.h PW_*), the number for the arc (num), the chart's history (pts: kPwPoints, only a chart's);
// src: its source's word on the lists (src=, "" - the add-on's name); locked: not to be switched on (locked=1: the
// add-on's key missing), never drawn. About 800 bytes (a chart's 240 more), in the add-on's own array: as many as it
// declared (VestaTrip's dozens). VestaHome's own OBD2 widgets are ones too (obdwg.h, s_obdWg: key "obd.").
struct PlugWidget { wchar_t key[40], title[40], shortT[16], screen[24], value[24], unit[24], text[2][96], src[12], btn[12];
                    Icon ic; int state, span, npts; float num; PwScale sc; float* pts;
                    unsigned char kind, cw, ch; bool wide, big, image, shown, hidden, gone, hasNum, locked, taps;
                    HANDLE map; BYTE* view; int iw, ih; };   // the picture (4.1): its shared memory and size
struct Plugin {
    wchar_t    id[24], name[48], ver[16], dir[MAX_PATH];   // dir: its folder ("" - started from elsewhere)
    HWND       hwnd;                                       // its window (0 - not connected)
    bool       off;                                        // switched off: not started with VestaHome
    bool       met;                                        // it was connected since VestaHome started
    bool       lazy;                                       // ondemand.txt: started only by its tile or widget
    DWORD      startTick;                                  // started by its tile: opened once connected (plugpage.h)
    int        startScreen;                                //  - if this screen of ours is still shown
    Icon       icon;                                       // its tile's, kept while it is not connected
    int        sub;                                        // subscribed: 1 gps, 2 car, 4 media, 8 night, 16 keys
    int        minS1;                                      // its own screen + 1 it went back from with "back min=1"
                                                           // (minimized: its icon in the top bar), 0 none
    int        ns, nw, wcap;                               // wcap: wg's room (malloc)
    PlugScreen sc[kPlugScreens];
    PlugWidget* wg;
};
static Plugin s_plug[kPlugMax];
static VNav   s_nav;             // the route's next manoeuvre, from add-on s_navPlug ("nav")
static int    s_navPlug = -1;
static int    s_plugN;
static int    s_plugCur = -1, s_plugScr = -1;               // the add-on screen shown (S_PLUGIN)
static int    s_plugOpenP = -1, s_plugOpenS = -1;           // the one told "screen.open" (for its "screen.close")
static int    s_plugOwnP = -1, s_plugOwnS = -1;             // an add-on's own window in front (5.2)
// The add-on screens opened one over another (a row's link): the history keeps S_PLUGIN once, this stack which
// one (HU 2026-10-26: "back" on the second screen gave the second again, without its button).
static int    s_plugStack[8][2], s_plugStackN;

static bool PlugOwnsPid(DWORD pid)   // a connected add-on's process (GuardStuck: not taken for hung)
{
    for (int i = 0; i < s_plugN; i++) {
        DWORD p = 0;
        if (s_plug[i].hwnd && GetWindowThreadProcessId(s_plug[i].hwnd, &p) && p == pid)
            return true;
    }
    return false;
}

static bool PlugCanBack()   // an add-on screen under the one shown
{
    return s_screen == S_PLUGIN && s_plugStackN > 0;
}

static bool PlugBack()   // "back" on an add-on screen with another under it: that one
{
    if (!PlugCanBack())
        return false;
    s_plugStackN--;
    s_plugCur = s_plugStack[s_plugStackN][0];
    s_plugScr = s_plugStack[s_plugStackN][1];   // (on the page it was left on)
    s_screenTick = GetTickCount();
    return true;
}

static void MediaStep(int dir);
static void MediaToggle();

static void PlugSend(Plugin& p, const wchar_t* fmt, ...)
{
    if (!p.hwnd || !IsWindow(p.hwnd)) {
        p.hwnd = NULL;
        return;
    }
    va_list a;
    va_start(a, fmt);
    VhapSendV(p.hwnd, s_wnd, fmt, a);
    va_end(a);
}

// A panel / wheel button to the add-on whose window is in front, if it subscribed to "keys" (7): its answer 2 -
// it took the button, VestaHome does nothing with it; otherwise VestaHome's own action (the user 2026-10-26: the
// map's buttons must not take the media's and the phone's).
static bool PlugFront(const Plugin& p, HWND fg)   // its window in front - or its screen's own one (Android Auto, 5.2)
{
    if (fg == p.hwnd)
        return true;
    for (int k = 0; k < p.ns; k++)
        if (p.sc[k].own && p.sc[k].win && p.sc[k].win == fg)
            return true;
    return false;
}

static const wchar_t* VideoKeys()   // what the wheel's up / down do in a video (Настройки -> Медиа), for the add-ons' too
{
    return s_cfg.videoWheelSeek ? L"seek" : L"step";
}

static bool PlugKey(int key, int st, int kind)
{
    HWND fg = GetForegroundWindow();
    for (int i = 0; i < s_plugN; i++) {
        Plugin& p = s_plug[i];
        if (!(p.sub & 16) || !p.hwnd || !IsWindow(p.hwnd) || !PlugFront(p, fg))
            continue;
        if (VhapSend(p.hwnd, s_wnd, L"key\tcode=%d\tst=%d\tkind=%d\tvideo=%s", key, st, kind, VideoKeys()) == 2) {
            VLog(L"кнопка 0x%02X — дополнению %s", key, p.id);
            return true;
        }
    }
    return false;
}

static Plugin* PlugById(const wchar_t* id)
{
    for (int i = 0; i < s_plugN; i++)
        if (!_wcsicmp(s_plug[i].id, id))
            return &s_plug[i];
    return NULL;
}

static bool PlugRunning(const wchar_t* id)
{
    Plugin* p = PlugById(id);
    return p && p->hwnd && IsWindow(p->hwnd);
}

static Plugin* PlugByWnd(HWND h)
{
    for (int i = 0; i < s_plugN; i++)
        if (s_plug[i].hwnd == h)
            return &s_plug[i];
    return NULL;
}

static PlugScreen* PlugScreenOf(Plugin& p, const wchar_t* id, int* idx = NULL)
{
    for (int i = 0; i < p.ns; i++)
        if (!wcscmp(p.sc[i].id, id)) {
            if (idx)
                *idx = i;
            return &p.sc[i];
        }
    return NULL;
}

static Icon PlugIcon(const wchar_t* name)
{
    for (int i = 0; i < (int)(sizeof(kIconNames) / sizeof(kIconNames[0])); i++)
        if (!_wcsicmp(name, kIconNames[i].name))
            return kIconNames[i].ic;
    return IC_APPS;
}

// The add-ons minimized (BoomboxCE's «Свернуть», the user 2026-12-20: "back min=1" from its own window - it goes on,
// its music plays): the first from `from` still running and *ic its screen's icon (the top bar's mark, a tap opens
// that screen again); -1 none.
static int PlugMinNext(int from, Icon* ic)
{
    for (int i = from; i < s_plugN; i++) {
        const Plugin& p = s_plug[i];
        int s = p.minS1 - 1;
        if (s >= 0 && s < p.ns && p.hwnd && IsWindow(p.hwnd)) {
            *ic = PlugIcon(p.sc[s].icon);
            return i;
        }
    }
    return -1;
}

static int PlugOwnFirst(const Plugin& p)   // its first own-window screen (5.2), -1 none
{
    for (int i = 0; i < p.ns; i++)
        if (p.sc[i].own)
            return i;
    return -1;
}

// The connected add-ons' widgets into the user widgets' list (UserWidgetsScan calls it, before their order is read):
// key "p:<add-on>.<widget>", drawn by WUser, a tap - widget.tap to the add-on.
// OSMapsCE's map widget before it runs (the user 2026-10-31: on the main screen always): the first two of its
// favourite places (VestaCore vfavs, favorites.txt beside its exe; read again every 10 s) - a tap: OSMapsCE with the
// route there ("route" as its command line, or the command to the copy running); elsewhere - OSMapsCE opens.
static const wchar_t kOsmKey[] = L"p:OSMapsCE.map";
static VFavs s_osmFavs;
static DWORD s_osmFavsTick;

static int NaviApp();   // (vh_tasks.inc: OSMapsCE on the apps' list)
static void RunApp(int i);

// An add-on that took the navigation ("navi on=1", plugin-api.md 7.4: Android Auto while its session runs). Two
// navigators share the unit's memory and are slow together (the user 2026-12-11; was since 2026-11-17: OSMapsCE asked
// for opened the add-on's screen - the tester vhc19: «при попытке запустить osm map открывает АА»): asked which one
// goes (navipair.h) - OSMapsCE asked for during the session, or the session come with OSMapsCE running. The add-on
// closed = held ("aa.hold on=1") until OSMapsCE is gone.
static int   s_naviPlug = -1;
static int   s_npAsk;              // NP_*: the question on S_NAVIASK
static wchar_t s_npCmd[200];       // OSMapsCE's parameters for the start asked about ("" - a plain start)
static int   s_npHeld = -1;        // the add-on held for OSMapsCE
static bool  s_npSeen;             // OSMapsCE connected since the hold
static DWORD s_npTick;             // the hold's time
static bool  s_npPass;             // the start answered: past the gate
static void PlugOpen(Plugin& p, int s, bool push);   // (below)
static void AlertAdd(const AlertMsg& a);             // (vh_alertpop.inc)
static Plugin* OsmPlug();

static Plugin* NaviPlug()   // the add-on whose session runs, or NULL
{
    if (s_naviPlug < 0 || s_naviPlug >= s_plugN || !s_plug[s_naviPlug].hwnd || !IsWindow(s_plug[s_naviPlug].hwnd))
        return NULL;
    return &s_plug[s_naviPlug];
}

static void NaviPairShow(int ask)
{
    s_npAsk = ask;
    VLog(L"навигация: %s - спрашиваю", ask == NP_ASK_OSM ? L"OSMapsCE во время сеанса Android Auto"
                                                      : L"сеанс Android Auto при открытых OSM картах");
    HomeFront();
    if (s_screen != S_NAVIASK)
        Go(S_NAVIASK, true);
    Redraw();
}

static bool NaviPairGate(int i)   // RunApp of OSMapsCE: true - asked first (its parameters kept for the answer)
{
    if (s_npPass)
        return false;
    int ask = NaviPairAsk(NPE_OSM_START, NaviPlug() != NULL, OsmPlug() != NULL);
    if (ask == NP_NONE)
        return false;
    wcscpy(s_npCmd, s_apps[i].params);
    NaviPairShow(ask);
    return true;
}

static void NaviPairRun()   // OSMapsCE started as asked for
{
    int app = NaviApp();
    if (app < 0)
        return;
    wchar_t keep[200];
    wcscpy(keep, s_apps[app].params);
    wcscpy(s_apps[app].params, s_npCmd);
    s_npPass = true;
    RunApp(app);
    s_npPass = false;
    wcscpy(s_apps[app].params, keep);
}

static void NaviPairAct(int ask, int choice)   // the answer's actions (the question already off the screen)
{
    int act = NaviPairAnswer(ask, choice);
    Plugin* aa = NaviPlug();
    Plugin* osm = OsmPlug();
    VLog(L"навигация: ответ %d -%s%s%s", choice, act & NPA_HOLD_AA ? L" Android Auto закрыт" : L"",
         act & NPA_CLOSE_OSM ? L" OSMapsCE закрыт" : L"", act & NPA_RUN_OSM ? L" OSMapsCE открывается" : L"");
    if ((act & NPA_HOLD_AA) && aa) {
        PlugSend(*aa, L"aa.hold\ton=1");
        s_npHeld = (int)(aa - s_plug);
        s_npSeen = false;
        s_npTick = GetTickCount();
    }
    if ((act & NPA_CLOSE_OSM) && osm)
        PostMessage(osm->hwnd, WM_CLOSE, 0, 0);
    if (act & NPA_RUN_OSM)
        NaviPairRun();
    if ((act & NPA_FRONT_OSM) && osm && NaviApp() >= 0)
        RunApp(NaviApp());   // (running: raised)
    if ((act & NPA_FRONT_AA) && aa)
        PlugOpen(*aa, 0, true);
    Redraw();
}

static void NaviPairDo(int choice)   // the sheet's answer (NPC_*)
{
    int ask = s_npAsk;
    s_npAsk = NP_NONE;   // (so Back below does not cancel it)
    if (s_screen == S_NAVIASK)
        Back();
    NaviPairAct(ask, choice);
}

static void NaviPairBack()   // "back" on the question: its cancel (Back takes the screen off then)
{
    int ask = s_npAsk;
    s_npAsk = NP_NONE;
    if (ask != NP_NONE)
        NaviPairAct(ask, NPC_CANCEL);
}

static void NaviPairTick()   // every second: the held add-on let go when OSMapsCE is gone
{
    if (s_npHeld < 0)
        return;
    bool osm = OsmPlug() != NULL;
    s_npSeen = s_npSeen || osm;
    if (!NaviPairFree(true, osm, s_npSeen, GetTickCount() - s_npTick))
        return;
    if (s_npHeld < s_plugN && s_plug[s_npHeld].hwnd && IsWindow(s_plug[s_npHeld].hwnd))
        PlugSend(s_plug[s_npHeld], L"aa.hold\ton=0");
    VLog(L"навигация: OSMapsCE закрыт - Android Auto снова принимает телефон");
    s_npHeld = -1;
}

static void ScrNaviAsk(HDC dc)
{
    int top = Sheet(dc, 208);
    bool osm = s_npAsk == NP_ASK_OSM;
    Ico(dc, IC_MAP, kSheetInX, top + 14, 48, kText);
    T(dc, kSheetInX + 60, top + 48, osm ? L"Android Auto работает" : L"Подключился Android Auto", 24, kText, 700,
      AL_START, 600);
    T(dc, kSheetInX, top + 88, osm ? L"Вместе с OSM картами они тормозят. Закрыть Android Auto?"
                                   : L"Вместе с OSM картами они тормозят. Что закрыть?", 15, kMuted, 400, AL_START,
      kSheetInW);
    int w = (kSheetInW - 2 * kSheetGap) / 3;
    static const wchar_t* kOsm[3] = { L"Отмена", L"Закрыть AA", L"Открыть вместе" };
    static const wchar_t* kAa[3] = { L"Оставить оба", L"Отключить AA", L"Закрыть OSM" };
    const wchar_t** t = osm ? kOsm : kAa;
    Button(dc, kSheetInX, kSheetBtnY, w, kSheetBtnH, t[0], B_N, IC_NONE, 16, 0, A_NAVIASK, NPC_CANCEL);
    Button(dc, kSheetInX + w + kSheetGap, kSheetBtnY, w, kSheetBtnH, t[2], B_N, IC_NONE, 16, 0, A_NAVIASK, NPC_SECOND);
    Button(dc, kSheetInX + 2 * (w + kSheetGap), kSheetBtnY, w, kSheetBtnH, t[1], B_PRI, IC_NONE, 16, 0, A_NAVIASK,
           NPC_FIRST);
}

static Plugin* OsmPlug()   // OSMapsCE running and connected
{
    Plugin* p = PlugById(L"OSMapsCE");
    return p && p->hwnd && IsWindow(p->hwnd) ? p : NULL;
}

static void OsmFavsRead()
{
    int app = NaviApp();
    if (app < 0 || (s_osmFavsTick && GetTickCount() - s_osmFavsTick < 10000))
        return;
    s_osmFavsTick = GetTickCount() | 1;
    wchar_t path[MAX_PATH];
    wcscpy(path, s_apps[app].path);
    wchar_t* slash = wcsrchr(path, L'\\');
    wcscpy(slash ? slash + 1 : path, L"favorites.txt");
#ifndef UNDER_CE
    DemoFavsPath(path);   // the PC: its own demo file (vh_demo.inc), never OSMapsCE's
#endif
    VFavsLoad(&s_osmFavs, path);
}

static void OsmGo(const wchar_t* cmd)   // OSMapsCE with a command: told if running, else started with it
{
    int app = NaviApp();
    if (app < 0)
        return;
    Plugin* p = OsmPlug();
    if (p) {   // running: the command, then to the front
        VhapSend(p->hwnd, s_wnd, L"%s", cmd);
        RunApp(app);
        return;
    }
    wchar_t keep[200];
    wcscpy(keep, s_apps[app].params);   // (its own parameters for this start only)
    wcsncpy(s_apps[app].params, cmd, 199);
    s_apps[app].params[199] = 0;
    RunApp(app);
    wcscpy(s_apps[app].params, keep);
}

static void OsmFavGo(int i)   // a favourite tapped: OSMapsCE, the route there
{
    if (i < 0 || i >= s_osmFavs.n)
        return;
    const VFav& f = s_osmFavs.f[i];
    wchar_t cmd[160];
    _snwprintf(cmd, 160, L"route\tlat=%.6f\tlon=%.6f\tname=%s", f.lat, f.lon, f.name);
    cmd[159] = 0;
    VLog(L"OSMapsCE: маршрут к «%s»", f.name);
    OsmGo(cmd);
}

static void OsmWidgetAppend()   // before it runs: the widget kept on the list, ours to draw
{
    if (OsmPlug() || NaviApp() < 0 || s_uwCount >= kWgUser)
        return;
    for (int i = 0; i < s_uwCount; i++)
        if (!wcscmp(s_uw[i].key, kOsmKey))
            return;
    UserWg& u = s_uw[s_uwCount++];
    memset(&u, 0, sizeof(u));
    wcscpy(u.key, kOsmKey);
    wcscpy(u.title, L"Карта OSM");
    u.ic = PlugIcon(L"map");
    u.wide = u.big = true;
    u.have = true;
    wcscpy(u.tap, L"plugin");
}

static void OsmWidgetDraw(HDC dc, int x, int y, int ww, int hh)
{
    OsmFavsRead();
    int n = s_osmFavs.n < 2 ? s_osmFavs.n : 2;
    for (int i = 0; i < n; i++)
        Button(dc, x + 16 + i * ((ww - 40) / 2 + 8), y + 60, (ww - 40) / 2, 64, s_osmFavs.f[i].name, B_N, IC_STAR, 18,
               0, A_OSMFAV, i);
    TWrap(dc, x + 16, y + (n ? 140 : 70), n ? L"маршрут туда — нажатие на адрес" :
          L"Избранное: долгое нажатие на карте → «В ИЗБРАННОЕ»", 15, kMuted, 400, ww - 32, 2, 0);
    T(dc, x + 16, y + hh - 22, L"нажмите, чтобы открыть карту", 14, kDim, 400, AL_START, ww - 32);
}

// The add-ons' widgets on the main screen's list: s_pwRef[k] is the k-th (its id WG_COUNT + s_uwCount + k) - an
// add-on and its widget there (p kPwOwn: VestaHome's own OBD2 ones, first). Made again when one comes or goes
// (PlugWgRefs); between, a stale one is NULL.
struct PwRef { unsigned char p, k; };
enum { kPwOwn = 255 };
static PwRef s_pwRef[kWgOwn + kWgPlug];
static bool  s_pwDirty;   // declared / taken away: the list made again within a second (PlugScreenWatch)

// VestaHome's own OBD2 widgets (free, the user 2026-12-13: from its own poll, obdwg.h): drawn as an add-on's, their
// values each second (ObdWgTick); hidden until switched on. ~17 KB with the air flow chart's history.
static PlugWidget s_obdWg[kObdWgMax];
static ObdHist    s_obdHist[kObdCharts];
static int        s_obdWgN;   // made: ObdWgCount() (ObdWgMake)

static void ObdWgMake()   // once: their keys, titles, units, looks, sizes
{
    for (int k = 0, c = 0; k < ObdWgCount() && !s_obdWgN; k++) {
        PlugWidget& g = s_obdWg[k];
        int v;
        PwKind kind;
        ObdWgOf(k, &v, &kind);
        const ObdLook& l = ObdLookOf(v);
        ObdWgKey(k, g.key, 40);
        wcscpy(g.title, l.title);
        wcscpy(g.shortT, l.shortT);
        wcscpy(g.unit, l.unit);
        wcscpy(g.src, L"OBD2");
        wcscpy(g.value, L"—");
        g.ic = IC_CAR;
        g.kind = (unsigned char)kind;
        g.cw = g.ch = (unsigned char)(kind == PW_TEXT ? 1 : 2);
        g.sc = l.sc;
        g.span = l.span;
        g.hidden = true;
        g.pts = kind == PW_CHART ? s_obdHist[c++].pts : NULL;
    }
    s_obdWgN = ObdWgCount();
}

static void PwRedraw(const PlugWidget* g);   // (below)

// Each second: the adapter's values into them (the charts' history too); a changed one drawn again
static void ObdWgTick()
{
    ObdInfo o;
    ObdGet(&o);
#ifndef UNDER_CE
    DemoObd(&o);   // (the PC build's demo head unit, vh_demo.inc)
#endif
    for (int k = 0, c = 0; k < s_obdWgN; k++) {
        PlugWidget& g = s_obdWg[k];
        int v;
        PwKind kind;
        ObdWgOf(k, &v, &kind);
        wchar_t t[24];
        bool alarm, was = g.hasNum;
        float num = 0;
        g.hasNum = ObdValue(o, v, t, 24, &num, &alarm);
        int npts = g.npts;
        if (kind == PW_CHART) {
            ObdHistTick(&s_obdHist[c], g.span, g.hasNum, num);
            g.npts = s_obdHist[c++].n;
        }
        if (!wcscmp(t, g.value) && g.hasNum == was && (!g.hasNum || num == g.num) && g.npts == npts &&
            (g.state == 3) == alarm)
            continue;
        wcscpy(g.value, t);
        g.num = num;
        g.state = alarm ? 3 : 0;
        PwRedraw(&g);
    }
}

static const wchar_t* PwIdOf(const PlugWidget& g)   // the widget's own id: its key after "p:<add-on>."
{
    const wchar_t* dot = wcschr(g.key + 2, L'.');
    return dot ? dot + 1 : g.key;
}

static PlugWidget* PwAt(int k, Plugin** pp = NULL)   // *pp: its add-on, NULL - VestaHome's own
{
    if (pp)
        *pp = NULL;
    if (k >= 0 && k < s_pwCount && s_pwRef[k].p == kPwOwn)
        return s_pwRef[k].k < s_obdWgN ? &s_obdWg[s_pwRef[k].k] : NULL;
    if (k < 0 || k >= s_pwCount || s_pwRef[k].p >= s_plugN || s_pwRef[k].k >= s_plug[s_pwRef[k].p].nw)
        return NULL;
    if (pp)
        *pp = &s_plug[s_pwRef[k].p];
    return &s_plug[s_pwRef[k].p].wg[s_pwRef[k].k];
}

static const wchar_t* WgKindWord(int id)   // an add-on widget's look on the lists: "круг · ", "график · ", ""
{
    const PlugWidget* g = PwAt(WgPlugOf(id));
    return !g ? L"" : g->kind == PW_GAUGE ? L"круг · " : g->kind == PW_CHART ? L"график · " : L"";
}

static int PwListId(const PlugWidget* g)   // its id on the list, -1 not there yet
{
    for (int k = 0; k < s_pwCount; k++)
        if (PwAt(k) == g)
            return WG_COUNT + s_uwCount + k;
    return -1;
}

static const wchar_t* PlugWgKey(int k)
{
    const PlugWidget* g = PwAt(k);
    return g ? g->key : L"";
}

static bool PlugWgHiddenNew(int k)
{
    const PlugWidget* g = PwAt(k);
    return g && g->hidden;
}

static void PlugWgSizes(int k, int* w, int* h)   // cells=, else the old size= (a single 2 x 2, wide 4 x 2, big 4 x 4)
{
    const PlugWidget* g = PwAt(k);
    *w = !g ? 2 : g->cw ? g->cw : g->big || g->wide ? 4 : 2;
    *h = !g ? 2 : g->ch ? g->ch : g->big ? 4 : 2;
}

static const wchar_t* PlugWgName(int k)
{
    const PlugWidget* g = PwAt(k);
    return g ? g->title : L"";
}

static Icon PlugWgIcon(int k)
{
    const PlugWidget* g = PwAt(k);
    return g ? g->ic : IC_APPS;
}

static void PlugWgRefs()   // VestaHome's own OBD2 widgets, then the connected add-ons' onto the list, in their order
{
    ObdWgMake();
    for (s_pwCount = 0; s_pwCount < s_obdWgN; s_pwCount++) {
        s_pwRef[s_pwCount].p = kPwOwn;
        s_pwRef[s_pwCount].k = (unsigned char)s_pwCount;
    }
    for (int i = 0; i < s_plugN; i++)
        for (int k = 0; (s_plug[i].hwnd || (s_plug[i].lazy && !s_plug[i].off)) && k < s_plug[i].nw && s_pwCount < s_obdWgN + kWgPlug; k++) {
            s_pwRef[s_pwCount].p = (unsigned char)i;
            s_pwRef[s_pwCount++].k = (unsigned char)k;
        }
}

static void PlugWidgetsAppend()   // (UserWidgetsScan: after the user's, before the order is read)
{
    OsmWidgetAppend();
    PlugWgRefs();
}

static void PlugWidgetFree(PlugWidget& g);   // (below)

// The order, the hidden ones and the places into home.widgets' and home.grid's texts (as SaveCfg makes them): an
// add-on's widgets about to go (bye, hello again, widget.del) keep theirs for when they come back.
static void HomeStateKeep()
{
    static wchar_t t[kHomeRaw];
    HomeWidgetsText(t, kHomeRaw);
    HomeGridText();
}

// OSMapsCE's widget came: ours of the same key (OsmWidgetAppend's, the last of s_uw) off the list. Both kept (since
// 2026-12-13), ours stayed in its place drawing nothing and the map went to another page (HU vhc24 2026-12-21).
static void OsmWidgetDrop()
{
    Plugin* p = OsmPlug();
    if (!p || !p->nw || !s_uwCount || wcscmp(s_uw[s_uwCount - 1].key, kOsmKey))
        return;
    EnterCriticalSection(&s_uwCs);
    s_uwCount--;
    LeaveCriticalSection(&s_uwCs);
}

static void PlugWgRefresh()   // the list's add-on part again, the order, hidden ones and places from the texts
{
    OsmWidgetDrop();
    PlugWgRefs();
    HomeWidgetsLoad(s_cfg.homeRaw);
    if (s_screen == S_WGEDIT) {   // (arranging: "Как было" by the ids of now)
        memcpy(s_edUndo, s_cfg.homeBox, sizeof(s_edUndo));
        memcpy(s_edUndoHide, s_cfg.homeHide, sizeof(s_edUndoHide));
    }
}

static void PlugWgDrop(Plugin& p)   // all its widgets gone (bye, hello again), their state kept first
{
    if (p.nw)
        HomeStateKeep();
    for (int k = 0; k < p.nw; k++)
        PlugWidgetFree(p.wg[k]);
    free(p.wg);
    p.wg = NULL;
    p.nw = p.wcap = 0;
}

static void PlugWgCompact(Plugin& p)   // the ones taken away (widget.del) out of its array, its room to what is left
{
    int n = 0;
    for (int k = 0; k < p.nw; k++)
        if (!p.wg[k].gone)
            p.wg[n++] = p.wg[k];
    p.nw = n;
    if (!n) {
        free(p.wg);
        p.wg = NULL;
        p.wcap = 0;
        return;
    }
    PlugWidget* m = n < p.wcap ? (PlugWidget*)realloc(p.wg, n * sizeof(PlugWidget)) : NULL;
    if (m) {
        p.wg = m;
        p.wcap = n;
    }
}

static int s_pwPage = -1;   // the home page to come back to: an on-demand add-on's hello takes its widget off for a moment,
                            // the last page with it

// Declared or taken away since: the list again (their state kept first, the taken away ones' places stay in the texts)
static void PlugWgRebuild()
{
    s_pwDirty = false;
    HomeStateKeep();
    for (int i = 0; i < s_plugN; i++)
        PlugWgCompact(s_plug[i]);
    PlugWgRefresh();
    if (s_pwPage >= 0)
        s_homePage = s_pwPage;   // (DrawHome keeps it within the pages)
    s_pwPage = -1;
    if (IsWindowVisible(s_wnd) && (s_screen == S_HOME || s_screen == S_WGEDIT || s_screen == S_SET_HOME))
        Redraw();
}

static void PwRedraw(const PlugWidget* g)   // its new values: only its rectangle, when it is on the page shown
{
    int id = g ? PwListId(g) : -1;
    RECT r;
    if (id >= 0 && WgShown(id) && s_screen == S_HOME && IsWindowVisible(s_wnd) && HomeRect(id, &r))
        RedrawArea(r.left, r.top, r.right, r.bottom);
}

static bool PlugWgTapKey(const wchar_t* key, int rx, int ry);   // (below)
static bool PlugStart(Plugin& p);
static PlugWidget* PlugWgNew(Plugin& p, const wchar_t* id);
static void PlugWidgetSet(PlugWidget& g, const wchar_t* cmd);

// (rx, ry: the tap from the widget's corner; -1000 none - a list's)
static bool PlugWidgetTap(const UserWg& u, int rx, int ry)   // OSMapsCE's map widget tapped (its key "p:"); false - not an add-on's
{
    return !wcsncmp(u.key, L"p:", 2) && PlugWgTapKey(u.key, rx, ry);
}

static void PlugWgTap(int k, int rx, int ry)   // an add-on's widget on the list tapped (VestaHome's own OBD2 one: the car's screen)
{
    Plugin* p;
    const PlugWidget* g = PwAt(k, &p);
    if (g && !p)
        Go(S_CAR, true);
    else if (g)
        PlugWgTapKey(g->key, rx, ry);
}

static bool PlugWgLocked(int k)   // locked=1: its add-on's key missing - not drawn, not to be switched on
{
    const PlugWidget* g = PwAt(k);
    return g && g->locked;
}

// A locked one tapped on the lists (its switch stays off): what it needs, its add-on named; on "Добавить" and below
static void PlugWgLockedSay(int k)
{
    static wchar_t s[80];
    Plugin* p;
    PwAt(k, &p);
    _snwprintf(s, 80, L"нужен ключ Соавтора (%s)", p ? p->name : L"");
    s[79] = 0;
    wcscpy(s_status, s_edMsg = s);
}

static const wchar_t* PlugWgSrc(int k)   // its source's word on the lists: src=, else its add-on's name
{
    Plugin* p;
    const PlugWidget* g = PwAt(k, &p);
    return !g ? L"" : g->src[0] || !p ? g->src : p->name;
}

static bool PlugBtnTapped(Plugin& p, const PlugWidget& g, int rx, int ry)   // on its button (btn=): no screen opened
{
    RECT r;
    int id = g.btn[0] ? PwListId(&g) : -1;
    if (id < 0 || !HomeRect(id, &r) || !PwBtnTap(rx, ry, r.right - r.left, r.bottom - r.top))
        return false;
    PlugSend(p, L"widget.tap\tid=%s\tbtn=1", PwIdOf(g));
    return true;
}

// An add-on's widget tapped: its screen, or the event; a picture's with taps=1 (4.1): only the event with the point in
// the picture - the add-on decides (its buttons drawn in it)
static bool PlugWgTapKey(const wchar_t* key, int rx, int ry)
{
    wchar_t pid[24];
    const wchar_t* dot = wcschr(key + 2, L'.');
    if (!dot)
        return true;
    int n = (int)(dot - key - 2) < 23 ? (int)(dot - key - 2) : 23;
    wcsncpy(pid, key + 2, n);
    pid[n] = 0;
    Plugin* p = PlugById(pid);
    if (!wcscmp(key, kOsmKey) && !OsmPlug()) {   // OSMapsCE not running: it opens
        if (NaviApp() >= 0)
            RunApp(NaviApp());
        return true;
    }
    if (!p || (p->lazy && PlugStart(*p)))
        return true;
    for (int k = 0; k < p->nw; k++)
        if (!p->wg[k].gone && !wcscmp(p->wg[k].key, key)) {
            int s, px, py;
            if (PlugBtnTapped(*p, p->wg[k], rx, ry))
                continue;
            bool in = p->wg[k].image && PwImageTap(rx, ry, p->wg[k].iw, p->wg[k].ih, &px, &py);
            if (in && p->wg[k].taps) {
                PlugSend(*p, L"widget.tap\tid=%s\tx=%d\ty=%d", PwIdOf(p->wg[k]), px, py);
                continue;
            }
            if (p->wg[k].screen[0] && PlugScreenOf(*p, p->wg[k].screen, &s) && p->sc[s].own) {
                PlugOpen(*p, s, true);   // its own window over VestaHome's screen as it is (the tester 2026-12-08: VestaTrip's
            } else if (p->wg[k].screen[0] && PlugScreenOf(*p, p->wg[k].screen, &s)) {   // widget went through an
                s_plugCur = (int)(p - s_plug);                                          // empty add-on screen: «назад» twice)
                s_plugScr = s;
                p->sc[s].page = 0;
                Go(S_PLUGIN, true);
            }
            if (in)
                PlugSend(*p, L"widget.tap\tid=%s\tx=%d\ty=%d", PwIdOf(p->wg[k]), px, py);
            else
                PlugSend(*p, L"widget.tap\tid=%s", PwIdOf(p->wg[k]));
        }
    return true;
}

static void PlugOwnClose()   // the add-on's own window goes, VestaHome comes back
{
    if (s_plugOwnP >= 0 && s_plugOwnP < s_plugN && s_plugOwnS < s_plug[s_plugOwnP].ns) {
        Plugin& p = s_plug[s_plugOwnP];
        PlugSend(p, L"screen.close\tid=%s", p.sc[s_plugOwnS].id);
    }
    s_plugOwnP = s_plugOwnS = -1;
    ShowWindow(s_wnd, SW_SHOW);
    SetForegroundWindow(s_wnd);
    Redraw();
}

static void PlugOpen(Plugin& p, int s, bool push = true)
{
    PlugScreen& sc = p.sc[s];
    if (sc.own) {   // its own window over the whole screen (5.2)
        p.minS1 = 0;   // (no longer minimized: its top bar mark goes)
        if (!sc.win || !IsWindow(sc.win))
            return;
        s_plugOwnP = (int)(&p - s_plug);
        s_plugOwnS = s;
        PlugSend(p, L"screen.open\tid=%s", sc.id);
        SetWindowPos(sc.win, HWND_TOPMOST, 0, 0, 800, 480, SWP_SHOWWINDOW);
        SetForegroundWindow(sc.win);
        return;
    }
    sc.page = 0;   // (opened: its first page; come back to - the one it was left on)
    if (push && s_screen == S_PLUGIN) {   // over another add-on screen: remembered here, not in the history
        if (s_plugStackN < 8) {
            s_plugStack[s_plugStackN][0] = s_plugCur;
            s_plugStack[s_plugStackN][1] = s_plugScr;
            s_plugStackN++;
        }
        s_plugCur = (int)(&p - s_plug);
        s_plugScr = s;
        s_screenTick = GetTickCount();
        Redraw();
        return;
    }
    Go(S_PLUGIN, push);   // (Go empties the stack: a fresh start)
    s_plugCur = (int)(&p - s_plug);
    s_plugScr = s;
    Redraw();
}

// The bottom bar's "Дополнения" (plugpage.h): with at least one add-on, found or connected; it opens the page.
static int PlugNavCount()
{
    return s_plugN > 0 ? 1 : 0;
}

static Icon PlugNavIcon(int)
{
    return IC_PLUGIN;
}

static const wchar_t* PlugNavLabel(int)
{
    return L"Дополнения";
}

// An add-on's tile on the page: the screen it opens (plugpage.h), or kPlugTileSettings
static int PlugTileOf(const Plugin& p)
{
    bool nav[kPlugScreens];
    for (int s = 0; s < p.ns; s++)
        nav[s] = p.sc[s].nav;
    return PlugTileScreen(p.hwnd != NULL, p.off, p.ns, nav);
}

// The add-ons page: the tiles as the programs', 4 x 2 (kPlugMax); the icon of the screen the tap opens (none yet - a
// puzzle piece); switched off or not connected - dim, its tap opens "Settings -> Add-ons" (its switch there); ended
// by itself - as a live one, the tap starts it.
static void DrawPlugins(HDC dc)
{
    Frame(dc, L"Дополнения", A_BACK);
    for (int i = 0; i < s_plugN; i++) {
        const Plugin& p = s_plug[i];
        int x = 16 + (i % 4) * 194, y = kAppY + (i / 4) * kAppStep, t = PlugTileOf(p);
        bool starts = PlugTileStarts(p.hwnd != NULL, p.off, p.met, p.dir[0] != 0);
        bool live = t != kPlugTileSettings || starts, d = Zone(x, y, 184, kAppH, A_PLUGTILE, i);
        AppTile(dc, x, y, d, false);
        Ico(dc, p.ns ? PlugIcon(p.sc[t != kPlugTileSettings ? t : 0].icon) : p.met ? p.icon : IC_PLUGIN, x + 60, y + 16, 64, d ? kInk : live ? kText : kDim);
        T(dc, x + 92, y + 110, p.name, 15, d ? kInk : live ? kMuted : kDim, d ? 700 : 600, AL_MID, 168);
    }
}

static bool PlugRun(const Plugin& p)   // its program started (it connects by itself: "hello")
{
    wchar_t exe[MAX_PATH];
    _snwprintf(exe, MAX_PATH, L"%s%s.exe", p.dir, p.id);
    exe[MAX_PATH - 1] = 0;
    PROCESS_INFORMATION pi;
    wchar_t args[MAX_PATH + 8];   // (on demand: "/vh" - its window hidden until we open its screen)
#ifdef UNDER_CE
    wcscpy(args, L"/vh");
    bool ok = CreateProcess(exe, p.lazy ? args : NULL, NULL, NULL, FALSE, 0, NULL, NULL, NULL, &pi) != 0;
#else
    STARTUPINFO si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    _snwprintf(args, MAX_PATH + 8, L"\"%s\" /vh", exe);
    bool ok = CreateProcess(exe, p.lazy ? args : NULL, NULL, NULL, FALSE, 0, NULL, p.dir, &si, &pi) != 0;
#endif
    if (!ok)
        return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

// ondemand.txt in an add-on's folder (the user 2026-12-29: BoomboxCE started with VestaHome, its window flashed): it is
// not started with us, only by its tile or widget. The file, UTF-8: "name=" and "icon=" of its tile, and its "widget"
// commands as shown while it does not run (plugin-api.md 1). Read again when it ends.
static void PlugLazyRead(Plugin& p)
{
    wchar_t path[MAX_PATH], id[24];
    _snwprintf(path, MAX_PATH, L"%sondemand.txt", p.dir);
    path[MAX_PATH - 1] = 0;
    wchar_t* text = p.dir[0] ? ReadText(path) : NULL;
    p.lazy = text != NULL;
    for (wchar_t* l = text; l;) {
        wchar_t* end = wcspbrk(l, L"\r\n");
        if (end)
            *end = 0;
        if (!wcsncmp(l, L"addon\t", 6)) {
            VhapField(l, L"name", p.name, 48);
            p.icon = VhapField(l, L"icon", id, 24) ? PlugIcon(id) : IC_PLUGIN;
        } else if (!wcsncmp(l, L"widget\t", 7) && VhapField(l, L"id", id, 24)) {
            PlugWidget* g = PlugWgNew(p, id);
            if (g)
                PlugWidgetSet(*g, l);
        }
        l = end ? end + 1 : NULL;
    }
    free(text);
    p.met = p.met || p.lazy;   // (its tile starts it: plugpage.h)
}

static bool PlugStart(Plugin& p)   // by its tile or widget; true - started or starting, false - it runs (or can't be)
{
    if (p.hwnd && !IsWindow(p.hwnd))
        p.hwnd = NULL;
    if (PlugTileWaits(p.startTick, GetTickCount()))   // (starting: a second tap would start another copy)
        return true;
    if (!PlugTileStarts(p.hwnd != NULL, p.off, p.met, p.dir[0] != 0))
        return false;
    bool ok = PlugRun(p);
    VLog(L"дополнение: %s не работало - %s", p.id, ok ? L"запущено" : L"не запустилось");
    _snwprintf(s_status, 96, ok ? L"%s запускается…" : L"%s не запускается", p.name);
    s_status[95] = 0;
    if (ok) {
        p.startTick = GetTickCount() | 1;
        p.startScreen = s_screen;
    }
    return true;
}

// Its tile. An add-on that ended by itself (crashed) is started again: its tile used to lead to its switch only, off
// and on by hand (the desk unit 2026-12-23).
static void PlugTileTap(int i)
{
    if (i < 0 || i >= s_plugN)
        return;
    Plugin& p = s_plug[i];
    if (PlugStart(p))
        return;
    int t = PlugTileOf(p);
    if (t == kPlugTileSettings)
        Go(S_SET_PLUGINS, true);
    else
        PlugOpen(s_plug[i], t);
}

// Once a second: an add-on started by its tile or widget has connected and declared its screen - opened, if ours is
// still the one it was started from
static void PlugStartTick()
{
    for (int i = 0; i < s_plugN; i++) {
        Plugin& p = s_plug[i];
        int t = PlugTileOf(p);
        if (!p.startTick || (PlugTileWaits(p.startTick, GetTickCount()) &&
                             (t == kPlugTileSettings || (p.sc[t].own && !p.sc[t].win))))
            continue;
        p.startTick = 0;
        if (t != kPlugTileSettings && s_screen == p.startScreen && IsWindowVisible(s_wnd)) {
            s_status[0] = 0;   // ("запускается…")
            PlugOpen(p, t);
        }
    }
}

// An add-on's own sound (Android Auto, "sound"): the MCU's source watched; another source taken (MODE) - the add-on
// told "sound.lost" once (soundlost.h), until its sound starts again.
static int s_plugSound = -1, s_soundSrc = -1;   // the add-on, the MCU's source last seen

static int AddonSoundPlug()
{
    return s_plugSound;
}

// "playing" (plugin-api.md 7.3): what the add-on's music plays now
// The access point for wireless Android Auto (the user 2026-12-10, apaa.h): VestaAuto's "wifi.ap on=1" when the
// phone opens AA's channel over Bluetooth, "on=0" (or its "bye") when it is gone - down a minute later.
static ApAa    s_apAa;
static wchar_t s_apAaWho[24];   // the add-on that asked

// Its button "По Wi-Fi" does everything (the user 2026-12-28: too many switches to set): "wifi.ap on=1 all=1" - the
// Wi-Fi's radio on as the access point whatever the settings, the BT modem's internet (NetAaTick) with "link=1" (the
// session runs); "on=0" - all as it was (none of it goes into the ini), "now=1" - without the minute.
static bool s_aaAll;

static void ApAaAll(const wchar_t* cmd)   // before the request itself
{
    wchar_t v[4];
    if (!VhapField(cmd, L"all", v, 4) || v[0] != L'1')
        return;
    if (!s_aaAll)
        VLog(L"сеть: Android Auto по Wi-Fi - точка доступа ГУ и BT-модем, пока он включён");
    s_aaAll = true;
    if (!s_netAa)
        WifiEnable(true);
    NetAaSet(true, VhapField(cmd, L"link", v, 4) && v[0] == L'1');
}

static void ApAaAllOver()   // the access point is not Android Auto's any more: as the settings have it
{
    if (!s_aaAll)
        return;
    s_aaAll = false;
    NetAaSet(false, false);
    WifiEnable(s_cfg.wifiOn);
    VLog(L"сеть: Android Auto по Wi-Fi закончен - как было: %s", s_cfg.netMode == NM_PAN ? L"BT-модем" : L"Wi-Fi");
}

static void ApAaAskNow(const wchar_t* who, bool on)
{
    if (!on && wcscmp(who, s_apAaWho))
        return;   // (another add-on's bye)
    WifiInfo w;
    WifiGet(&w);
    bool apUp = w.state == WIFI_AP && !w.apAuto, held = s_apAa.held;
    int r = ApAaAsk(&s_apAa, on, s_cfg.wifiApAa || s_aaAll, apUp, GetTickCount());
    if (on)
        wcsncpy(s_apAaWho, who, 23);
    else if (!s_apAa.held)
        ApAaAllOver();   // (up by hand: left up)
    if (r == APAA_REFUSED)
        VLog(L"wifi: %s просит точку доступа - «Для Android Auto» выключено (Настройки → Wi-Fi)", who);
    else if (r == APAA_UP) {
        if (!held)
            VLog(L"wifi: точка доступа для Android Auto (%s)%s", who, s_cfg.wifiOn || s_aaAll ? L"" : L" - но Wi-Fi выключен");
        WifiApManual(true);
    } else if (!on && held)
        VLog(L"wifi: %s - телефон ушёл, точка доступа ещё минуту", who);
}

static bool ApAaMode()
{
    return s_cfg.wifiApAa;
}

static void ApAaTickNow()   // once a second
{
    if (ApAaTick(&s_apAa, s_cfg.wifiApAa || s_aaAll, GetTickCount()) != APAA_DOWN)
        return;
    VLog(L"wifi: точка доступа для Android Auto выключена - Wi-Fi как был");
    WifiApManual(false);
    ApAaAllOver();
}

static void PlugPlaying(Plugin* p, const wchar_t* cmd)
{
    wchar_t v[16];
    s_ap.have = true;
    s_ap.plug = (int)(p - s_plug);
    s_ap.title[0] = s_ap.artist[0] = s_ap.album[0] = s_ap.app[0] = s_ap.art[0] = 0;
    VhapField(cmd, L"title", s_ap.title, 96);
    VhapField(cmd, L"artist", s_ap.artist, 96);
    VhapField(cmd, L"album", s_ap.album, 96);
    VhapField(cmd, L"app", s_ap.app, 32);
    VhapField(cmd, L"art", s_ap.art, MAX_PATH);
    s_ap.state = VhapField(cmd, L"state", v, 16) ? (!wcscmp(v, L"play") ? 2 : !wcscmp(v, L"pause") ? 3 : 1) : 1;
    s_ap.pos = VhapField(cmd, L"pos", v, 16) ? _wtoi(v) : 0;
    s_ap.len = VhapField(cmd, L"len", v, 16) ? _wtoi(v) : 0;
    s_ap.tick = GetTickCount();
    RECT r;
    if (s_screen == S_HOME && IsWindowVisible(s_wnd) && HomeMediaRect(&r))
        RedrawArea(r.left, r.top, r.right, r.bottom);
}

// Our own player (music, the internet radio) starts while an add-on's music holds the sound: the add-on told its
// sound is gone (sound.lost, as when the MCU's source turns) - both played at once before (BoomboxCE 2026-12-19).
static void AddonSoundTaken()
{
    if (s_plugSound < 0 || s_plugSound >= s_plugN)
        return;
    VLog(L"дополнение %s: наш плеер забрал звук (sound.lost)", s_plug[s_plugSound].id);
    PlugSend(s_plug[s_plugSound], L"sound.lost\tsrc=%d", s_src);
    s_plugSound = -1;
}

static void AddonKey(int dir)   // the "now playing" widget's buttons for the add-on's music
{
    if (s_ap.plug >= 0 && s_ap.plug < s_plugN)
        PlugSend(s_plug[s_ap.plug], L"media.key\tkey=%s\tvideo=%s", dir < 0 ? L"prev" : dir > 0 ? L"next" : L"toggle",
                 VideoKeys());
}

static void PlugSoundWatch()
{
    if (s_plugSound < 0 || s_plugSound >= s_plugN)
        return;
    int now = s_src;
    if (!SoundLost(s_soundSrc, now)) {
        s_soundSrc = now;
        return;
    }
    VLog(L"дополнение %s: источник MCU %d -> %d, свой звук потерян (sound.lost)", s_plug[s_plugSound].id, s_soundSrc, now);
    PlugSend(s_plug[s_plugSound], L"sound.lost\tsrc=%d", now);
    s_plugSound = -1;
}

// The data an add-on subscribed to (7): each second; gps while a fix is fresh, car - the sensors with data (their
// number as the key, VestaHome/docs/plugin-api.md), media and night when they change.
static bool s_pairOffer;   // the add-ons told to show their Bluetooth services

static void PlugPairTell(Plugin& p)
{
    if (p.hwnd)
        PlugSend(p, L"bt.pair\ton=%d", s_pairOffer ? 1 : 0);
}

// A phone being paired: the add-ons' Bluetooth services shown (the user 2026-12-24: "all the services at the pairing")
static void PlugPairOffer()
{
    static DWORD s_until;
    bool on = BtPairOffer(s_screen == S_BT_PAIRED || s_screen == S_BT_PAIRNEW || s_screen == S_BT_PAIRASK,
                          GetTickCount(), &s_until);
    if (on == s_pairOffer)
        return;
    s_pairOffer = on;
    VLog(L"bt: службы дополнений для сопряжения %s", on ? L"показаны" : L"убраны");
    for (int i = 0; i < s_plugN; i++)
        PlugPairTell(s_plug[i]);
}

static void PlugData()
{
    static int s_night0 = -1;
    static wchar_t s_media0[160];
    wchar_t media[160];
    Icon ic = SaverNowPlaying(media, 160);
    (void)ic;
    bool mediaNew = wcscmp(media, s_media0) != 0, nightNew = s_night0 != (s_night ? 1 : 0);
    // Bluetooth (api 3, 2026-11-17: VestaAuto offers it to Android Auto - the phone takes the car's HFP for calls):
    // the unit's address, the phone connected and its HFP state
    static wchar_t s_bt0[80];
    wchar_t bt[80], unit[24] = L"", phone[18] = L"";
    BtState st;
    int hf = BtGet(&st, NULL) ? st.hf : -1;
    static DWORD s_btAsked;   // the unit's address: asked of the MCU until it answers, every 30 s (sheet 41, 2026-11-19:
    LONG attach, wraps;       // only "Details" asked for it - Android Auto never got it)
    if (!McuBtAddr(unit, 24) && McuState(&attach, &wraps) > 0 && (!s_btAsked || GetTickCount() - s_btAsked > 30000)) {
        s_btAsked = GetTickCount();
        McuSend0("SPApi_SendRadioRequestBTAddress");
    }
    if (s_cfg.btOwner == BTO_OBD)   // Bluetooth is the adapter's: no address - Android Auto offers the phone no Bluetooth
        unit[0] = 0;                // (vhcan20 2026-12-16: it turned the phone's BT on again and again, took the calls)
    if (hf >= 1 && st.devAddr[0])
        BtText(st.devAddr, phone, 18);
    _snwprintf(bt, 80, L"bt\tunit=%s\tphone=%s\thf=%d", unit, phone, hf);
    bt[79] = 0;
    bool btNew = wcscmp(bt, s_bt0) != 0;
    // the theme's accent: to every add-on when it changes (welcome has it at first; the user's rule 2026-10-26 -
    // the add-ons' accents and highlights are VestaHome's)
    static COLORREF s_accent0 = (COLORREF)-1;
    bool accentNew = s_accent0 != (COLORREF)-1 && s_accent0 != kOrange;
    s_accent0 = kOrange;
    for (int i = 0; i < s_plugN; i++) {
        Plugin& p = s_plug[i];
        if (accentNew && p.hwnd)
            PlugSend(p, L"theme\taccent=%06X", (unsigned)(GetRValue(kOrange) << 16 | GetGValue(kOrange) << 8 |
                                                           GetBValue(kOrange)));
        if (!p.hwnd || !(p.sub & 0xFF))
            continue;
        bool first = (p.sub & 0x100) != 0;
        p.sub &= 0xFF;
        if (p.sub & 1) {
            Gps g;
            GpsGet(&g);
            if (GpsFresh(g, 5000))
                PlugSend(p, L"gps\tfix=1\tlat=%.6f\tlon=%.6f\tspeed=%d\tcourse=%d", g.lat, g.lon, CarKmh(),
                         (int)g.course);
            else if (first)
                PlugSend(p, L"gps\tfix=0");
        }
        if (p.sub & 2) {
            wchar_t s[480], v[32];
            int n = _snwprintf(s, 480, L"car");
            for (int id = 0; id < kCarSensors && n < 440; id++)
                if (CarSensor(id, v, 32))
                    n += _snwprintf(s + n, 480 - n, L"\t%d=%s", id, v);
            s[479] = 0;
            PlugSend(p, L"%s", s);
        }
        if ((p.sub & 4) && (mediaNew || first))
            PlugSend(p, L"media\ttitle=%s\tplaying=%d", media, media[0] ? 1 : 0);
        if ((p.sub & 8) && (nightNew || first))
            PlugSend(p, L"night\tvalue=%d", s_night ? 1 : 0);
        if ((p.sub & 32) && (btNew || first))
            PlugSend(p, L"%s", bt);
    }
    wcscpy(s_bt0, bt);
    wcscpy(s_media0, media);
    s_night0 = s_night ? 1 : 0;
}

static void PlugItemSet(PlugItem& it, const wchar_t* cmd)   // the fields a command names
{
    wchar_t v[128];
    if (VhapField(cmd, L"type", v, 12)) wcscpy(it.type, v);
    if (VhapField(cmd, L"label", v, 48)) wcscpy(it.label, v);
    if (VhapField(cmd, L"sub", v, 128)) wcscpy(it.sub, v);
    if (VhapField(cmd, L"value", v, 48)) wcscpy(it.value, v);
    if (VhapField(cmd, L"options", v, 64)) wcscpy(it.options, v);
    if (VhapField(cmd, L"link", v, 24)) wcscpy(it.link, v);
    if (VhapField(cmd, L"secret", v, 4)) it.secret = v[0] == L'1';
}

// A widget's text fields and their room (characters); the scale's numbers (min=, max=, warn=, warnlow=).
static const struct { const wchar_t* key; int at, cap; } kPwTexts[] = {
    { L"title", offsetof(PlugWidget, title), 40 }, { L"short", offsetof(PlugWidget, shortT), 16 },
    { L"screen", offsetof(PlugWidget, screen), 24 }, { L"value", offsetof(PlugWidget, value), 24 },
    { L"unit", offsetof(PlugWidget, unit), 24 }, { L"text", offsetof(PlugWidget, text), 96 },
    { L"text2", offsetof(PlugWidget, text) + 96 * sizeof(wchar_t), 96 }, { L"src", offsetof(PlugWidget, src), 12 },
    { L"btn", offsetof(PlugWidget, btn), 12 } };
static const struct { const wchar_t* key; int num, has; } kPwScale[] = {
    { L"min", offsetof(PwScale, lo), offsetof(PwScale, hasLo) }, { L"max", offsetof(PwScale, hi), offsetof(PwScale, hasHi) },
    { L"warn", offsetof(PwScale, warn), offsetof(PwScale, hasWarn) },
    { L"warnlow", offsetof(PwScale, warnLow), offsetof(PwScale, hasWarnLow) } };

static void PlugWidgetSize(PlugWidget& g, const wchar_t* cmd)   // size= (the old: 1, 2 / 2x1, big / 2x2), cells=
{
    wchar_t v[8];
    int w, h;
    if (VhapField(cmd, L"size", v, 8)) {
        g.wide = !wcscmp(v, L"2") || !wcscmp(v, L"2x1");
        g.big = !wcscmp(v, L"big") || !wcscmp(v, L"2x2");
    }
    if (VhapField(cmd, L"cells", v, 8) && PwCells(v, &w, &h)) {
        g.cw = (unsigned char)w;
        g.ch = (unsigned char)h;
    }
}

static void PlugWidgetNums(PlugWidget& g, const wchar_t* cmd)   // num= (a value without it: no number), points=
{
    static wchar_t v[1024];   // (points: 60 numbers)
    if (VhapField(cmd, L"value", v, 24))
        g.hasNum = false;
    if (VhapField(cmd, L"num", v, 24))
        g.hasNum = PwNum(v, &g.num);
    for (int i = 0; i < (int)(sizeof(kPwScale) / sizeof(kPwScale[0])); i++)
        if (VhapField(cmd, kPwScale[i].key, v, 24))
            *(bool*)((char*)&g.sc + kPwScale[i].has) = PwNum(v, (float*)((char*)&g.sc + kPwScale[i].num));
    if (!VhapField(cmd, L"points", v, 1024))
        return;
    if (!g.pts)
        g.pts = (float*)malloc(kPwPoints * sizeof(float));
    g.npts = g.pts ? PwPoints(v, g.pts, kPwPoints) : 0;
}

static void PlugWidgetSet(PlugWidget& g, const wchar_t* cmd)
{
    wchar_t v[96];
    for (int i = 0; i < (int)(sizeof(kPwTexts) / sizeof(kPwTexts[0])); i++)
        if (VhapField(cmd, kPwTexts[i].key, v, kPwTexts[i].cap))
            wcscpy((wchar_t*)((char*)&g + kPwTexts[i].at), v);
    if (VhapField(cmd, L"icon", v, 16))
        g.ic = PlugIcon(v);
    PlugWidgetSize(g, cmd);
    if (VhapField(cmd, L"kind", v, 8))
        g.kind = (unsigned char)PwKindOf(v);
    if (VhapField(cmd, L"span", v, 8))
        g.span = _wtoi(v);
    if (VhapField(cmd, L"hidden", v, 4))
        g.hidden = v[0] == L'1';
    if (VhapField(cmd, L"locked", v, 4))
        g.locked = v[0] == L'1';
    if (VhapField(cmd, L"image", v, 8))
        g.image = v[0] == L'1';
    if (VhapField(cmd, L"taps", v, 4))   // (the picture's taps its own: no screen opened, the point sent - BoomboxCE)
        g.taps = v[0] == L'1';
    PlugWidgetNums(g, cmd);
    if (VhapField(cmd, L"state", v, 8))
        g.state = !wcscmp(v, L"ok") ? 1 : !wcscmp(v, L"warn") ? 2 : !wcscmp(v, L"alert") ? 3 : 0;
}

// The picture widget (4.1): VestaHome makes the shared memory - 16 bytes ('VHIM', width, height, frame number), then
// RGB565 rows top down - and tells the add-on its name and size; the field under the caption.
struct PlugImHead { DWORD magic, w, h, seq; };

static void PlugWidgetFree(PlugWidget& g)
{
    if (g.view)
        UnmapViewOfFile(g.view);
    if (g.map)
        CloseHandle(g.map);
    free(g.pts);
    g.view = NULL;
    g.map = NULL;
    g.pts = NULL;
    g.npts = 0;
}

// ... for a widget of w x h px. Its size in the memory's name: the add-on may still hold the memory of before.
static void PlugWidgetImage(Plugin& p, PlugWidget& g, int w, int h)
{
    PlugWidgetFree(g);
    PwImageSize(w, h, &g.iw, &g.ih);
    wchar_t name[64];
    _snwprintf(name, 64, L"VHAP_%s_%s_%dx%d", p.id, PwIdOf(g), g.iw, g.ih);
    name[63] = 0;
    DWORD size = sizeof(PlugImHead) + g.iw * g.ih * 2;
    g.map = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, size, name);
    g.view = g.map ? (BYTE*)MapViewOfFile(g.map, FILE_MAP_ALL_ACCESS, 0, 0, size) : NULL;
    if (!g.view) {
        VLog(L"дополнение: %s.%s - нет общей памяти для картинки (%u)", p.id, PwIdOf(g), GetLastError());
        PlugWidgetFree(g);
        return;
    }
    PlugImHead* hd = (PlugImHead*)g.view;
    hd->magic = 0x4D494856;   // 'VHIM'
    hd->w = g.iw;
    hd->h = g.ih;
    hd->seq = 0;
    g.shown = false;
    PlugSend(p, L"widget.size	id=%s	w=%d	h=%d	shm=%s", PwIdOf(g), g.iw, g.ih, name);
}

static bool PlugWidgetDraw(HDC dc, const UserWg& w, int x, int y, int ww, int hh)   // OSMapsCE's before it runs
{
    if (wcscmp(w.key, kOsmKey) || OsmPlug())
        return false;
    OsmWidgetDraw(dc, x, y, ww, hh);
    return true;
}

static void PlugImageDraw(HDC dc, const PlugWidget& g, int x, int y, int ww, int hh)   // the picture widget's frame
{
    const PlugImHead* h = g.view ? (const PlugImHead*)g.view : NULL;
    if (!h || !h->seq) {
        T(dc, x + ww / 2, y + hh / 2 + 8, L"ждём картинку…", 16, kMuted, 600, AL_MID);
        return;
    }
    Pic pic;
    pic.w = g.iw;
    pic.h = g.ih;
    pic.px = (unsigned short*)(g.view + sizeof(PlugImHead));
    pic.px32 = NULL;
    BlitPic(pic, x + kPwImX, y + kPwImY, 10);
}

// ---- an add-on's widget drawn (API 3, plugin-api.md 4): VestaHome's look - the theme's card, the accent, "stop" for
// a warning; the numbers by plugwg.h.
static bool PwAlarm(const PlugWidget& g)   // state=warn / alert, or the number past warn / warnlow
{
    return g.state >= 2 || (g.hasNum && PwWarned(g.sc, g.num));
}

static void PlugBtnDraw(HDC dc, const PlugWidget& g, int x, int y, const PwBox& b, bool d)   // btn=: a pill with its word
{
    int w = b.r - b.l, h = b.b - b.t;
    R(dc, x + b.l, y + b.t, w, h, h / 2 < 18 ? h / 2 : 18, d ? kInk : Mix(kText, kPanel2, 36));
    T(dc, x + b.l + w / 2, y + b.t + h / 2 + 5, g.btn, 15, kText, 700, AL_MID, w - 12);
}

// A row of cells with a button: the caption, the value with its unit, the text under them - left of the button
static void PlugBtnRowDraw(HDC dc, const PlugWidget& g, int x, int y, int h, const PwBox& b, bool d)
{
    int top = y + (h - 77) / 2, right = x + b.l - 8;
    COLORREF mg = d ? kInk : kMuted;
    T(dc, x + 12, top + 20, g.shortT[0] ? g.shortT : g.title, 12, mg, 400, AL_START, right - x - 12);
    int end = T(dc, x + 12, top + 46, g.value[0] ? g.value : L"—", 22, d ? kInk : PwAlarm(g) ? kStop : kText, 700,
                AL_START, right - x - 12);
    if (g.unit[0] && end + 4 < right)
        T(dc, end + 4, top + 46, g.unit, 11, mg, 400, AL_START, right - end - 4);
    T(dc, x + 12, top + 66, g.text[0], 12, mg, 400, AL_START, right - x - 12);
}

// One cell (or a row of them): the short caption small, the value big with its unit small after it.
static void PlugSmallDraw(HDC dc, const PlugWidget& g, int x, int y, int w, int h, bool d)
{
    int top = y + (h - 77) / 2;
    T(dc, x + 12, top + 28, g.shortT[0] ? g.shortT : g.title, 12, d ? kInk : kMuted, 400, AL_START, w - 24);
    int end = T(dc, x + 12, top + 58, g.value[0] ? g.value : L"—", 22, d ? kInk : PwAlarm(g) ? kStop : kText, 700,
                AL_START, w - 24);
    if (g.unit[0] && end + 4 < x + w - 12)
        T(dc, end + 4, top + 58, g.unit, 11, d ? kInk : kMuted, 400, AL_START, x + w - 12 - end - 4);
}

static int GaugeWidth(void* dc, const wchar_t* s, int size) { return TextWidth((HDC)dc, s, size, 700); }

// The arc (as «Скорость»'s) over the card under its caption (plugwg PwGaugeLayout): the band with its warning parts
// reddish, lit up to the number (in "stop" past warn / warnlow) with its tip, the value in the middle, its unit under
// it, min and max beside the band's ends.
static void PlugGaugeDraw(HDC dc, const PlugWidget& g, int x, int y, int w, int h, bool d)
{
    const wchar_t* v = g.value[0] ? g.value : L"—";
    PwGauge a;
    PwGaugeLayout(x, y, w, h, v, g.unit[0] != 0, GaugeWidth, dc, &a);
    int cx = a.cx, cy = a.cy;
    PwScale s = g.sc;
    s.lo = s.hasLo ? s.lo : 0;
    s.hi = s.hasHi ? s.hi : 100;
    GaugeArc(cx, cy, a, g.hasNum ? PwGaugeShare(s, g.num) : -1, g.sc.hasWarn ? PwGaugeShare(s, g.sc.warn) : 2,
             g.sc.hasWarnLow ? PwGaugeShare(s, g.sc.warnLow) : -1, PwAlarm(g), d);
    T(dc, cx, a.base, v, a.big, d ? kInk : g.hasNum ? kText : kDim, 700, AL_MID);
    if (g.unit[0])
        T(dc, cx, a.ubase, g.unit, 12, d ? kInk : kMuted, 400, AL_MID, a.uw);
    wchar_t n[16];
    PwNumText(s.lo, n, 16);
    T(dc, cx - a.ex, a.ly, n, 11, d ? kInk : kDim, 400, AL_START, a.ex - 6);
    PwNumText(s.hi, n, 16);
    T(dc, cx + a.ex, a.ly, n, 11, d ? kInk : kDim, 400, AL_END, a.ex - 6);
}

// The chart's line over its area, the newest point marked; points evenly from left to right.
static void PlugChartLine(HDC dc, const PlugWidget& g, int l, int t, int pw, int ph, COLORREF line, COLORREF area)
{
    float lo, hi;
    PwRange(g.sc, g.pts, g.npts, &lo, &hi);
    POINT p[kPwPoints + 2];
    for (int i = 0; i < g.npts; i++) {
        p[i].x = l + (g.npts > 1 ? i * pw / (g.npts - 1) : pw);
        p[i].y = PwY(g.pts[i], lo, hi, t, ph);
    }
    p[g.npts].x = p[g.npts - 1].x;   // the area down to the bottom
    p[g.npts].y = t + ph;
    p[g.npts + 1].x = p[0].x;
    p[g.npts + 1].y = t + ph;
    HGDIOBJ ob = SelectObject(dc, SolidBrush(C(area))), op = SelectObject(dc, SolidPen(0, 0));
    Polygon(dc, p, g.npts + 2);
    SelectObject(dc, SolidPen(2, C(line)));
    Polyline(dc, p, g.npts);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    Disc(dc, p[g.npts - 1].x, p[g.npts - 1].y, 4, line);
}

// The chart: the value big under the caption, the period, the visible part's most and least small on the right, the
// line of points= below (no points yet: the word).
static void PlugChartDraw(HDC dc, const PlugWidget& g, int x, int y, int w, int h, bool d)
{
    COLORREF mg = d ? kInk : kDim;
    int end = T(dc, x + 16, y + 74, g.value[0] ? g.value : L"—", 30, d ? kInk : PwAlarm(g) ? kStop : kText, 700,
                AL_START, w - 110);
    if (g.unit[0])
        T(dc, end + 6, y + 74, g.unit, 13, d ? kInk : kMuted, 400, AL_START, x + w - 100 - end);
    wchar_t s[24], n[16];
    PwSpanText(g.span, s, 24);
    T(dc, x + w - 16, y + 29, s, 11, mg, 400, AL_END, 80);
    if (!g.npts) {
        T(dc, x + w / 2, y + (h + 90) / 2, L"копим данные…", 13, mg, 400, AL_MID, w - 32);
        return;
    }
    float mn, mx;
    PwMinMax(g.pts, g.npts, &mn, &mx);
    PwNumText(mx, n, 16);
    _snwprintf(s, 24, L"макс %s", n);
    T(dc, x + w - 16, y + 56, s, 11, mg, 400, AL_END, 90);
    PwNumText(mn, n, 16);
    _snwprintf(s, 24, L"мин %s", n);
    T(dc, x + w - 16, y + 74, s, 11, mg, 400, AL_END, 90);
    PlugChartLine(dc, g, x + 16, y + 88, w - 32, h - 102, d ? kInk : kOrange, d ? kOrange : Mix(kOrange, kPanel2, 70));
}

// An add-on's widget k on the list, in its rectangle: one cell (or a row) - the caption and the number; bigger - by
// its kind: the picture, the arc, the chart, the text (as the user widgets').
static void PlugBigDraw(HDC dc, const PlugWidget& g, int x, int y, int w, int h, bool d, int btnW)
{
    if (g.image)
        PlugImageDraw(dc, g, x, y, w, h);
    else if (g.kind == PW_GAUGE)
        PlugGaugeDraw(dc, g, x, y, w, h, d);
    else if (g.kind == PW_CHART)
        PlugChartDraw(dc, g, x, y, w, h, d);
    else
        WgValueBody(dc, x, y, w, d, g.state, g.value, g.unit, g.text[0], g.text[1], btnW);
}

static void WPlug(HDC dc, int x, int y, int w, int h, int k)
{
    const PlugWidget* g = PwAt(k);
    if (!g)
        return;
    bool cell = (w < 200 || h < 120) && !g->image;
    bool d = Widget(dc, x, y, w, h, cell ? NULL : g->title, g->ic, A_USERWG, s_uwCount + k);
    PwBox b;
    bool btn = g->btn[0] && !g->image && PwBtnBox(w, h, &b);
    if (cell && btn)
        PlugBtnRowDraw(dc, *g, x, y, h, b, d);
    else if (cell)
        PlugSmallDraw(dc, *g, x, y, w, h, d);
    else
        PlugBigDraw(dc, *g, x, y, w, h, d, btn ? kPwBtnW + 8 : 0);
    if (btn)
        PlugBtnDraw(dc, *g, x, y, b, d);
}

static PlugWidget* PlugWgFind(Plugin& p, const wchar_t* id, bool gone)   // by its own id; gone: a taken away one too
{
    for (int k = 0; k < p.nw; k++)
        if ((gone || !p.wg[k].gone) && !wcscmp(PwIdOf(p.wg[k]), id))
            return &p.wg[k];
    return NULL;
}

// "widget" of an id not there: at the end of its array (grown 8 at a time), or one taken away back - as new; NULL: no
// room (kPlugWidgets) or the key too long for the ini's 39 characters
static PlugWidget* PlugWgNew(Plugin& p, const wchar_t* id)
{
    PlugWidget* g = PlugWgFind(p, id, true);
    if (g) {
        PlugWidgetFree(*g);
    } else {
        if (p.nw == kPlugWidgets || wcslen(p.id) + wcslen(id) + 3 >= 40)
            return NULL;
        if (p.nw == p.wcap) {
            PlugWidget* m = (PlugWidget*)realloc(p.wg, (p.wcap + 8) * sizeof(PlugWidget));
            if (!m)
                return NULL;
            p.wg = m;
            p.wcap += 8;
        }
        g = &p.wg[p.nw++];
    }
    memset(g, 0, sizeof(*g));
    _snwprintf(g->key, 40, L"p:%s.%s", p.id, id);
    g->ic = IC_APPS;
    s_pwDirty = true;   // (onto the list within a second: an add-on declares dozens at once)
    return g;
}

// The manoeuvre to show in the top bar: not when its navigator is gone, nor while its own picture is on the screen -
// the widget says the same.
static bool NavChipGet(VNav* n)
{
    if (!s_nav.on || s_navPlug < 0 || !s_plug[s_navPlug].hwnd || !IsWindow(s_plug[s_navPlug].hwnd))
        return false;
    const Plugin& p = s_plug[s_navPlug];
    for (int k = 0; k < p.nw; k++)
        if (p.wg[k].image && p.wg[k].shown)
            return false;
    *n = s_nav;
    return true;
}

static void NavChipTap()
{
    if (s_navPlug >= 0 && s_plug[s_navPlug].hwnd)
        PlugSend(s_plug[s_navPlug], L"nav.tap");
}

// A command from an add-on's window from (WM_COPYDATA). Unknown commands and fields are passed over.
static void PlugReceive(HWND from, const wchar_t* cmd)
{
    wchar_t verb[24], id[24], v[96];
    int n = 0;
    while (cmd[n] && cmd[n] != L'\t' && n < 23) {
        verb[n] = cmd[n];
        n++;
    }
    verb[n] = 0;
    if (!wcscmp(verb, L"hello")) {
        VhapField(cmd, L"id", id, 24);
        if (!id[0])
            return;
        Plugin* p = PlugById(id);
        if (!p && s_plugN < kPlugMax) {   // started from elsewhere: known from now
            p = &s_plug[s_plugN++];
            memset(p, 0, sizeof(*p));
            wcscpy(p->id, id);
        }
        if (!p)
            return;
        p->hwnd = VhapField(cmd, L"hwnd", v, 16) ? (HWND)wcstoul(v, NULL, 16) : from;
        if (!p->hwnd)
            p->hwnd = from;
        VhapField(cmd, L"name", p->name, 48);
        if (!p->name[0])
            wcscpy(p->name, id);
        VhapField(cmd, L"ver", p->ver, 16);
        p->met = true;
        p->icon = IC_PLUGIN;
        p->minS1 = 0;
        bool had = p->nw > 0;
        if (p->lazy)
            s_pwPage = s_homePage;
        PlugWgDrop(*p);   // (declared again after each hello)
        p->ns = 0;
        if (had)
            PlugWgRefresh();
        VLog(L"дополнение: %s (%s %s) подключено", p->id, p->name, p->ver);
        PlugSend(*p, L"welcome\tapi=%d\tvh=%s\tnight=%d\taccent=%06X\tlang=ru\tsupport=%d\tunit=%s", kPlugApi,
                 VhVersion(), s_night ? 1 : 0,
                 (unsigned)(GetRValue(kOrange) << 16 | GetGValue(kOrange) << 8 | GetBValue(kOrange)), s_support,
                 s_unitId);
        MachineAskSoon();   // (it reads the unit's ID from the MCU ring itself)
        PlugEqTell();   // (the fine equalizer's gains: an add-on that plays sound filters it the same)
        if (s_pairOffer)
            PlugPairTell(*p);
        if (s_screen == S_SET_PLUGINS && IsWindowVisible(s_wnd))
            Redraw();
        return;
    }
    Plugin* p = PlugByWnd(from);
    if (!p && VhapField(cmd, L"from", id, 24))
        p = PlugById(id);
    if (!p)
        return;   // not said hello
    if (!wcscmp(verb, L"play")) {   // an add-on's WAV file over the radio (api 4)
        wchar_t path[MAX_PATH];
        VhapField(cmd, L"file", path, MAX_PATH);
        ClipPlay(path, VhapField(cmd, L"vol", v, 4) ? _wtoi(v) : 100);
    } else if (!wcscmp(verb, L"voice")) {   // an add-on's voice prompt: the radio down while it speaks (as the beep's)
        VhapField(cmd, L"on", v, 4);
        s_plugVoice = v[0] == L'1';
        if (s_plugVoice || !s_voice)
            NaviVoice(s_plugVoice);
    } else if (!wcscmp(verb, L"sound") && VhapField(cmd, L"on", v, 4) && v[0] == L'0') {
        // its music is over (the user 2026-11-21: AA's cable out, "Занято Android Auto" stayed till MODE)
        VLog(L"дополнение %s: своего звука больше нет", p->id);
        if (s_plugSound == (int)(p - s_plug))
            s_plugSound = -1;
        if (s_ap.plug == (int)(p - s_plug))
            s_ap.have = false;
        Redraw();
    } else if (!wcscmp(verb, L"sound")) {   // an add-on's own music starts (Android Auto): ours paused, the MCU's
        VLog(L"дополнение %s: свой звук - наши плееры на паузу, источник медиа", p->id);   // source to media
        OursQuiet();
        MediaSource();
        s_plugSound = (int)(p - s_plug);
        s_soundSrc = s_src;
    } else if (!wcscmp(verb, L"navi")) {   // the add-on takes the navigation / gives it back
        VhapField(cmd, L"on", v, 4);
        int me = (int)(p - s_plug);
        VLog(L"навигация: %s %s", p->id, v[0] == L'1' ? L"взяло навигацию" : L"отдало навигацию");
        if (v[0] == L'1')
            s_naviPlug = me;
        else if (s_naviPlug == me)
            s_naviPlug = -1;
        if (v[0] == L'1' && NaviPairAsk(NPE_AA_START, true, OsmPlug() != NULL) == NP_ASK_AA)
            NaviPairShow(NP_ASK_AA);
    } else if (!wcscmp(verb, L"osm.track")) {   // VestaTrip: a trip's route on OSMapsCE ("track\tfile=..", through us:
        OsmGo(cmd + 4);                         // asked first during Android Auto's session)
    } else if (!wcscmp(verb, L"playing")) {
        PlugPlaying(p, cmd);
    } else if (!wcscmp(verb, L"wifi.ap")) {   // wireless Android Auto: the phone wants the access point / is gone
        VhapField(cmd, L"on", v, 4);
        bool on = v[0] == L'1';
        if (on)
            ApAaAll(cmd);
        ApAaAskNow(p->id, on);
        if (on && VhapField(cmd, L"anew", v, 4) && v[0] == L'1')
            WifiApAnew();
        if (!on && VhapField(cmd, L"now", v, 4) && v[0] == L'1' && !wcscmp(p->id, s_apAaWho))
            ApAaNow(&s_apAa, GetTickCount());
    } else if (!wcscmp(verb, L"phone.usb")) {   // Android Auto by cable chosen there: its driver on (the user
        if (!s_cfg.phoneUsb) {                  // 2026-12-28: switched off once, the cable and Carlinkit were dead)
            VLog(L"телефон по USB: включаю - выбран Android Auto по кабелю");
            s_cfg.phoneUsb = s_on[T_PHONE_USB] = true;
            SaveCfg();
            PhoneUsbSet(true);
        }
    } else if (!wcscmp(verb, L"nav")) {
        VNavParse(cmd, &s_nav);
        s_navPlug = (int)(p - s_plug);
        if (IsWindowVisible(s_wnd))
            RedrawArea(0, 0, 800, 56);
    } else if (!wcscmp(verb, L"bye")) {
        VLog(L"дополнение: %s отключилось", p->id);
        ApAaAskNow(p->id, false);   // (gone with its phone: the access point down a minute later)
        if (s_navPlug == (int)(p - s_plug))
            s_navPlug = -1;
        if (s_plugSound == (int)(p - s_plug))
            s_plugSound = -1;
        if (s_ap.plug == (int)(p - s_plug))
            s_ap.have = false;
        if (s_naviPlug == (int)(p - s_plug))
            s_naviPlug = -1;
        if (s_plugVoice && !s_voice)   // (gone mid-prompt: the radio back)
            NaviVoice(false);
        s_plugVoice = false;
        PlugWgDrop(*p);
        if (PlugTileOf(*p) != kPlugTileSettings)   // (its tile stays as it was: the tap starts it again)
            p->icon = PlugIcon(p->sc[PlugTileOf(*p)].icon);
        p->hwnd = NULL;
        p->ns = 0;
        p->minS1 = 0;
        if (p->lazy && !s_quitting)
            PlugLazyRead(*p);   // (its widgets again, as while it does not run)
        if (!s_quitting)   // (at the exit: no rescan - it would start the widgets' fetch)
            UserWidgetsScan();
        if (s_screen == S_PLUGIN && s_plugCur == (int)(p - s_plug))
            Back();
        Redraw();
    } else if (!wcscmp(verb, L"widget") || !wcscmp(verb, L"widget.set")) {
        VhapField(cmd, L"id", id, 24);
        PlugWidget* g = PlugWgFind(*p, id, false);
        if (g) {
            if (!wcscmp(verb, L"widget"))   // declared anew: locked only if it says so (HU 2026-12-15: VestaTrip's
                g->locked = false;           //  sensors declared locked before the unit's ID, then again with no field)
            PlugWidgetSet(*g, cmd);
            PwRedraw(g);
        } else if (!wcscmp(verb, L"widget") && (g = PlugWgNew(*p, id)) != NULL) {
            PlugWidgetSet(*g, cmd);   // a new one: on the list (and in "Widgets of home"), hidden or not as set
            if (g->image) {   // (as its cells are now; as it is placed or made bigger - PlugImageFit)
                WgBox b = { 0, 0, 0, g->cw ? g->cw : 4, g->ch ? g->ch : g->big ? 4 : 2 };
                WgPlace at = WgPlaceOf(b);
                PlugWidgetImage(*p, *g, at.w, at.h);
            }
        }
    } else if (!wcscmp(verb, L"widget.del")) {   // (API 3) taken away: its place kept in home.grid as a gone add-on's
        VhapField(cmd, L"id", id, 24);
        PlugWidget* g = PlugWgFind(*p, id, false);
        if (g) {
            PlugWidgetFree(*g);
            g->gone = true;
            s_pwDirty = true;
        }
    } else if (!wcscmp(verb, L"widget.frame")) {   // a new picture: only this widget redrawn, when it is in sight
        VhapField(cmd, L"id", id, 24);
        PwRedraw(PlugWgFind(*p, id, false));
    } else if (!wcscmp(verb, L"screen")) {
        VhapField(cmd, L"id", id, 24);
        PlugScreen* s = PlugScreenOf(*p, id);
        if (!s) {
            if (p->ns == kPlugScreens)
                return;
            s = &p->sc[p->ns++];
            memset(s, 0, sizeof(*s));
            wcscpy(s->id, id);
        }
        VhapField(cmd, L"title", s->title, 48);
        VhapField(cmd, L"icon", s->icon, 16);
        if (VhapField(cmd, L"nav", v, 8))
            s->nav = v[0] == L'1';
        if (VhapField(cmd, L"own", v, 8))
            s->own = v[0] == L'1';
        if (VhapField(cmd, L"cols", v, 8))   // (2: the values in two columns - VestaTrip, the user 2026-12-01)
            s->cols = v[0] == L'2' ? 2 : 1;
        if (VhapField(cmd, L"page", v, 8))   // (the page to show: 0 the first; else the one it was left on)
            s->page = _wtoi(v);
        if (s->nav)
            Redraw();   // a new button in the bottom bar
    } else if (!wcscmp(verb, L"window")) {   // the own window of a screen (own=1)
        VhapField(cmd, L"screen", v, 24);
        PlugScreen* s = PlugScreenOf(*p, v);
        if (s && VhapField(cmd, L"hwnd", v, 16))
            s->win = (HWND)wcstoul(v, NULL, 16);
    } else if (!wcscmp(verb, L"back")) {   // its own window closed: VestaHome in front again
        int s = s_plugOwnP == (int)(p - s_plug) ? s_plugOwnS : PlugOwnFirst(*p);
        p->minS1 = VhapField(cmd, L"min", v, 8) && v[0] == L'1' && s >= 0 ? s + 1 : 0;   // (minimized: the mark)
        PlugOwnClose();
    } else if (!wcscmp(verb, L"away")) {   // its own window gave the screen to another program (VestaTrip's route on
        s_plugOwnP = s_plugOwnS = -1;      // OSMapsCE, vhc19 2026-12-11): forgotten, VestaHome stays behind
    } else if (!wcscmp(verb, L"subscribe")) {
        VhapField(cmd, L"what", v, 96);
        p->sub = (wcsstr(v, L"gps") ? 1 : 0) | (wcsstr(v, L"car") ? 2 : 0) | (wcsstr(v, L"media") ? 4 : 0) |
                 (wcsstr(v, L"night") ? 8 : 0) | (wcsstr(v, L"keys") ? 16 : 0) | (wcsstr(v, L"bt") ? 32 : 0);
        p->sub |= 0x100;   // (the first round sends everything)
    } else if (!wcscmp(verb, L"media")) {   // the source playing: toggle / next / prev
        VhapField(cmd, L"cmd", v, 16);
        if (!wcscmp(v, L"next") || !wcscmp(v, L"prev"))
            MediaStep(!wcscmp(v, L"next") ? 1 : -1);
        else if (!wcscmp(v, L"toggle") || !wcscmp(v, L"play") || !wcscmp(v, L"pause"))
            MediaToggle();
    } else if (!wcscmp(verb, L"do")) {   // VestaHome's own action (vhaction.h; VestaSmartHome: the phone's assistant)
        VhapField(cmd, L"name", v, 24);
        VhDo(VhActionName(v), p->name);
        if (IsWindowVisible(s_wnd))
            Redraw();
    } else if (!wcscmp(verb, L"screen.clear")) {
        VhapField(cmd, L"id", id, 24);
        PlugScreen* s = PlugScreenOf(*p, id);
        if (s)
            s->n = 0;
    } else if (!wcscmp(verb, L"item") || !wcscmp(verb, L"item.set")) {
        VhapField(cmd, L"screen", v, 24);
        PlugScreen* s = PlugScreenOf(*p, v);
        if (!s)
            return;
        VhapField(cmd, L"id", id, 24);
        int k = 0;
        while (k < s->n && wcscmp(s->it[k].id, id))
            k++;
        if (k == s->n) {
            if (wcscmp(verb, L"item") || k == kPlugItems)
                return;
            memset(&s->it[k], 0, sizeof(PlugItem));
            wcscpy(s->it[k].id, id);
            s->n++;
        }
        PlugItemSet(s->it[k], cmd);
        if (s_screen == S_PLUGIN && s_plugCur == (int)(p - s_plug) && IsWindowVisible(s_wnd))
            SetTimer(s_wnd, TIMER_PLUGDRAW, kPlugDrawMs, NULL);   // (one frame for a burst: a screen's rows sent anew)
    } else if (!wcscmp(verb, L"alert")) {   // (API 6) a warning, a trouble: its window over everything, the glass
        AlertMsg a;
        memset(&a, 0, sizeof(a));
        a.plug = (int)(p - s_plug);
        VhapField(cmd, L"title", a.title, 64);
        VhapField(cmd, L"text", a.text, 200);
        VhapField(cmd, L"kind", a.kind, 16);
        VhapField(cmd, L"id", a.id, 24);
        a.error = VhapField(cmd, L"level", v, 8) && !wcscmp(v, L"error");
        AlertAdd(a);
    } else if (!wcscmp(verb, L"notify")) {
        VhapField(cmd, L"text", v, 96);
        _snwprintf(s_status, 96, L"%s", v);
        s_status[95] = 0;
        if (IsWindowVisible(s_wnd))
            Redraw();
    } else if (!wcscmp(verb, L"open")) {
        VhapField(cmd, L"screen", v, 24);
        int s;
        if (PlugScreenOf(*p, v, &s)) {
            ShowWindow(s_wnd, SW_SHOW);
            SetForegroundWindow(s_wnd);
            PlugOpen(*p, s);
        }
    }
}

// An add-on's rows came: one frame for them all (HU 2026-12-16: VestaTrip sends its settings' rows anew on each
// change - a frame for each of them, ~20 in a row, the screen drawn over and over)
static void PlugDrawDue()
{
    KillTimer(s_wnd, TIMER_PLUGDRAW);
    if (s_screen == S_PLUGIN && IsWindowVisible(s_wnd))
        Redraw();
}

// The picture made anew when its widget is of another size than it (resized, the bar moved: the user 2026-12-23 -
// BoomboxCE's went over its card's edge)
static void PlugImageFit(Plugin& p, PlugWidget& g, const RECT& r)
{
    int w, h;
    PwImageSize(r.right - r.left, r.bottom - r.top, &w, &h);
    if (w != g.iw || h != g.ih)
        PlugWidgetImage(p, g, r.right - r.left, r.bottom - r.top);
}

// Each second (and on leaving the screen): "screen.open" / "screen.close" to the add-on whose screen came / went;
// "widget.show" to the picture widgets that came into sight or left it (no frames drawn for nothing).
static void PlugScreenWatch()
{
    PlugPairOffer();
    PlugData();
    PlugSoundWatch();
    if (s_plugOwnP >= 0 && GetForegroundWindow() == s_wnd && IsWindowVisible(s_wnd))
        s_plugOwnP = s_plugOwnS = -1;   // VestaHome in front again without "back" (a key, the camera): just forgotten
    if (s_pwDirty)
        PlugWgRebuild();
    ObdWgTick();
    for (int k = 0; k < s_pwCount; k++) {
        Plugin* pp = NULL;
        PlugWidget* g = PwAt(k, &pp);
        if (!g || !g->image || !g->view)
            continue;
        RECT r;
        int id = WG_COUNT + s_uwCount + k;
        bool shown = s_screen == S_HOME && VhSeen() && WgShown(id) && HomeRect(id, &r);
        if (shown)
            PlugImageFit(*pp, *g, r);
        if (shown != g->shown) {
            g->shown = shown;
            PlugSend(*pp, L"widget.show	id=%s	value=%d", PwIdOf(*g), shown ? 1 : 0);
        }
    }
    bool open = s_screen == S_PLUGIN || s_screen == S_PLUGTEXT;   // (the full text's window: over the screen)
    int p = open ? s_plugCur : -1, s = open ? s_plugScr : -1;
    if (p == s_plugOpenP && s == s_plugOpenS)
        return;
    if (s_plugOpenP >= 0 && s_plugOpenP < s_plugN && s_plugOpenS < s_plug[s_plugOpenP].ns)
        PlugSend(s_plug[s_plugOpenP], L"screen.close\tid=%s", s_plug[s_plugOpenP].sc[s_plugOpenS].id);
    s_plugOpenP = p;
    s_plugOpenS = s;
    if (p >= 0 && s >= 0 && s < s_plug[p].ns)
        PlugSend(s_plug[p], L"screen.open\tid=%s", s_plug[p].sc[s].id);
}

// The add-ons of one folder: <Name>\<Name>.exe; the ones not switched off are started, the ones known already passed over.
static void PluginsIn(const wchar_t* dir)
{
    wchar_t pat[MAX_PATH];
    _snwprintf(pat, MAX_PATH, L"%s*", dir);
    WIN32_FIND_DATA fd;
    HANDLE f = FindFirstFile(pat, &fd);
    if (f == INVALID_HANDLE_VALUE)
        return;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == L'.' || s_plugN == kPlugMax ||
            PlugById(fd.cFileName))
            continue;
        Plugin& p = s_plug[s_plugN];
        memset(&p, 0, sizeof(p));
        wcsncpy(p.id, fd.cFileName, 23);
        wcscpy(p.name, p.id);
        _snwprintf(p.dir, MAX_PATH, L"%s%s\\", dir, fd.cFileName);
        wchar_t exe[MAX_PATH], off[MAX_PATH];
        _snwprintf(exe, MAX_PATH, L"%s%s.exe", p.dir, fd.cFileName);
        if (GetFileAttributes(exe) == 0xFFFFFFFF)
            continue;
#ifdef UNDER_CE
        if (!PlugVolumeOk(exe)) {   // (plugvol.h: taken out, the add-on would die with its card)
            VLog(L"дополнение: %s на съёмном носителе - не запускаю (только \\ResidentFlash или \\SDMMC)", exe);
            _snwprintf(s_status, 96, L"%s на карте не запускается: перенесите в \\ResidentFlash", p.id);
            s_status[95] = 0;
            continue;
        }
#endif
        s_plugN++;
        _snwprintf(off, MAX_PATH, L"%sdisabled", p.dir);
        p.off = GetFileAttributes(off) != 0xFFFFFFFF;
        PlugLazyRead(p);
        if (p.off || p.lazy) {
            VLog(L"дополнение: %s %s", exe, p.off ? L"выключено" : L"запускается по нажатию");
            continue;
        }
        bool ok = PlugRun(p);
        VLog(L"дополнение: %s %s", exe, ok ? L"запущено" : L"не запустилось");
    } while (FindNextFile(f, &fd));
    FindClose(f);
}

// VHContent\VHPlugins on the partition, then on the built-in card (\SDMMC); the SD card's only to say they don't start
// from there (plugvol.h). Again when a card comes or goes.
static void PluginsStart()
{
    wchar_t dirs[kContentDirs + 1][MAX_PATH];
    int n = VhContentDirs(L"VHPlugins", dirs);
#ifdef UNDER_CE
    wcscpy(dirs[n++], dirs[1]);   // (the SD card's last)
    wcscpy(dirs[1], L"\\SDMMC\\VHContent\\VHPlugins\\");
#endif
    for (int i = 0; i < n; i++)
        PluginsIn(dirs[i]);
}

// VestaHome closes: the add-ons too - asked, waited for 3 s, the ones still there ended (the user 2026-11-18: an add-on
// hung stayed after the exit, its exe could not be replaced by an update until the unit was rebooted).
static void PluginsQuit()
{
    for (int i = 0; i < s_plugN; i++)
        PlugSend(s_plug[i], L"quit");
    DWORD t0 = GetTickCount();
    for (bool left = true; left && GetTickCount() - t0 < 3000;) {
        left = false;
        for (int i = 0; i < s_plugN; i++)
            left = left || (s_plug[i].hwnd && IsWindow(s_plug[i].hwnd));
        if (left)
            Sleep(100);
    }
    for (int i = 0; i < s_plugN; i++) {
        HWND h = s_plug[i].hwnd;
        DWORD pid = 0;
        if (!h || !IsWindow(h) || !GetWindowThreadProcessId(h, &pid) || !pid)
            continue;
#ifdef UNDER_CE
        HANDLE p = OpenProcess(0, FALSE, pid);   // (CE: no access rights - 0, as vh_apps.inc)
#else
        HANDLE p = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
#endif
        bool ok = p && TerminateProcess(p, 1);
        if (p)
            CloseHandle(p);
        VLog(L"выход: дополнение %s не закрылось за 3 с - %s", s_plug[i].id, ok ? L"завершено" : L"не завершается");
    }
}

static void PlugSwitch(int i)   // "Add-ons": on / off (the file "disabled" in its folder), started at once when on
{
    if (i < 0 || i >= s_plugN || !s_plug[i].dir[0])
        return;
    Plugin& p = s_plug[i];
    wchar_t off[MAX_PATH];
    _snwprintf(off, MAX_PATH, L"%sdisabled", p.dir);
    if (p.off) {
        DeleteFile(off);
        p.off = false;
        if (!p.lazy)
            PlugRun(p);
    } else {
        HANDLE h = CreateFile(off, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        p.off = true;
        PlugSend(p, L"quit");
    }
    s_pwDirty = s_pwDirty || p.lazy;   // (its widgets while it does not run: there or not)
    VLog(L"дополнение: %s %s", p.id, p.off ? L"выключено" : L"включено");
}

// Settings -> General -> Add-ons: each one found or connected, its state; on / off (they open from the add-ons page,
// the user 2026-11-30). More than six (kPlugMax 8): the rows scroll, the switch left of the arrows.
static void ScrSetPlugins(HDC dc)
{
    Settings(dc, S_SET_PLUGINS);
    if (!s_plugN) {
        EmptyList(dc, 40, 100, 700, L"Дополнений нет", L"программы дополнений — в VHContent\\VHPlugins на \\ResidentFlash или \\SDMMC");
        return;
    }
    bool scroll = s_plugN > 6;
    int y0 = scroll ? SetScrollBegin(dc, s_plugN) : 64, h = scroll ? kSetHS : kSetH, sx = scroll ? 48 : 0;
    for (int i = 0; i < s_plugN; i++) {
        Plugin& p = s_plug[i];
        int y = y0 + i * h, cy = y + (scroll ? kSetPad : 0);
        wchar_t sub[96];
        _snwprintf(sub, 96, L"%s%s%s", p.ver[0] ? p.ver : L"", p.ver[0] ? L" · " : L"",
                   p.hwnd ? L"подключено" : p.off ? L"выключено" : p.lazy ? L"запускается по нажатию" : L"не подключено");
        SetRow(dc, y, p.name, sub, i == s_plugN - 1, A_NONE, 0, h);
        if (p.dir[0]) {   // the switch (s_on is for the fixed ones: drawn here)
            bool on = !p.off != Zone(678 - sx, cy + 2, 92, 52, A_PLUGON, i);
            R(dc, 688 - sx, cy + 10, 72, 36, 18, on ? kOrange : kPanel2);
            Disc(dc, (on ? 742 : 706) - sx, cy + 28, on ? 14 : 13, on ? kInk : kDim);
        }
    }
    if (scroll)
        SetScrollEnd(dc);
}

// The add-on screen shown (S_PLUGIN, or under the full text's window), or NULL (the add-on gone)
static PlugScreen* PlugShown()
{
    if (s_plugCur < 0 || s_plugCur >= s_plugN || s_plugScr < 0 || s_plugScr >= s_plug[s_plugCur].ns)
        return NULL;
    return &s_plug[s_plugCur].sc[s_plugScr];
}

static int PlugPer(const PlugScreen& sc)   // the items on a page
{
    return kPlugRows * (sc.cols == 2 ? 2 : 1);
}

static void PlugPageArrow(int dir)   // A_PLUGPAGE
{
    PlugScreen* sc = PlugShown();
    if (sc)
        sc->page = PlugPageTurn(sc->page, dir, sc->n, PlugPer(*sc));
}

// One item of a two-column screen (cols=2): its label left, its value right in a half of the card (the values only:
// a page of 2 x kPlugRows figures - the user 2026-12-01, VestaTrip). A row: its link; a value cut: its full text.
static void PlugCell(HDC dc, const PlugItem& it, int i, int x, int y, bool last)
{
    bool row = !wcscmp(it.type, L"row");
    bool full = !PlugOwnTap(it.type) && (TCut(dc, it.label, 17, 400, 196) || TCut(dc, it.value, 19, 700, 156));
    bool d = (row || full) && Zone(x, y + 2, 376, 52, A_PLUGEV, i * 64 + (row ? 0 : 5));
    if (d)
        R(dc, x + 4, y + 2, 368, 52, 10, kOrange);
    T(dc, x + 16, y + 35, it.label, 17, d ? kInk : kMuted, 400, AL_START, 196);
    T(dc, x + 368, y + 35, it.value, 19, d ? kInk : kText, 700, AL_END, 156);
    if (!last)
        Sep(dc, x + 8, y + 55, 360);
}

// The label and sub of an item without a tap of its own (WRow's, text left of `right`); its text cut (or its value,
// valueCut) - a tap on zoneW opens the window of the full text. Returns whether it is pressed.
static bool PlugRow(HDC dc, int y, const PlugItem& it, int i, int right, int zoneW, bool valueCut, bool last)
{
    const wchar_t* sub = it.sub[0] ? it.sub : NULL;
    bool full = valueCut || RowCut(dc, right - 52, it.label, sub);
    return RowCore(dc, 24, y, 56, zoneW, 752, right - 52, it.label, sub, full ? A_PLUGEV : A_NONE, i * 64 + 5, last);
}

// An add-on's described screen: its items from the top, 56 px each, kPlugRows a page (cols=2: twice as many, two
// columns of values); the taps go back as events.
// arg of A_PLUGEV: item * 64 + what (0 tap, 1 toggle, 2 step -1, 3 step +1, 4 text, 5 the full text, 8 + n the n-th
// option).
static void ScrPlugin(HDC dc)
{
    PlugScreen* shown = PlugShown();
    if (!shown) {
        Frame(dc, L"Дополнение");
        T(dc, 400, 240, L"Дополнение отключилось", 20, kMuted, 600, AL_MID);
        return;
    }
    Plugin& p = s_plug[s_plugCur];
    PlugScreen& sc = *shown;
    Frame(dc, sc.title[0] ? sc.title : p.name);
    Panel(dc, 16, 64, 768, 344);
    int per = PlugPer(sc), pages = sc.n ? (sc.n + per - 1) / per : 1, page = PlugPageShown(sc.page, sc.n, per);
    for (int r = 0; r < per; r++) {
        int i = page * per + r, y = 68 + r % kPlugRows * 56;
        if (i >= sc.n)
            break;
        PlugItem& it = sc.it[i];
        if (sc.cols == 2) {   // (the first column down, then the second)
            PlugCell(dc, it, i, 16 + r / kPlugRows * 384, y, r % kPlugRows == kPlugRows - 1 || i == sc.n - 1);
            continue;
        }
        bool last = r == kPlugRows - 1 || i == sc.n - 1;
        const wchar_t* sub = it.sub[0] ? it.sub : NULL;
        if (!wcscmp(it.type, L"button")) {
            Button(dc, 32, y + 6, 736, 44, it.label, B_N, IC_NONE, 17, 0, A_PLUGEV, i * 64);
        } else if (!wcscmp(it.type, L"toggle")) {
            PlugRow(dc, y, it, i, 640, 616, false, last);
            bool on = (it.value[0] == L'1') != Zone(678, y + 2, 92, 52, A_PLUGEV, i * 64 + 1);
            R(dc, 688, y + 10, 72, 36, 18, on ? kOrange : kPanel2);
            Disc(dc, on ? 742 : 706, y + 28, on ? 14 : 13, on ? kInk : kDim);
        } else if (!wcscmp(it.type, L"seg")) {
            PlugRow(dc, y, it, i, 340, 316, false, last);
            const wchar_t* opt[6];
            wchar_t buf[64];
            wcscpy(buf, it.options);
            int n = 0;
            for (wchar_t* t = buf; *t && n < 6;) {
                opt[n++] = t;
                wchar_t* bar = wcschr(t, L'|');
                if (!bar)
                    break;
                *bar = 0;
                t = bar + 1;
            }
            int cur = _wtoi(it.value), w = 416, cw = n ? (w - 4) / n : w;
            R(dc, 352, y + 6, w, 44, 22, kPanel2);
            for (int k = 0; k < n; k++) {
                int cx = 354 + k * cw;
                bool on = Zone(cx, y + 6, cw, 44, A_PLUGEV, i * 64 + 8 + k) || k == cur;
                if (on)
                    R(dc, cx, y + 8, cw, 40, 20, kOrange);
                T(dc, cx + cw / 2, y + 34, opt[k], 14, on ? kInk : kMuted, 700, AL_MID, cw - 6);
            }
        } else if (!wcscmp(it.type, L"stepper")) {
            PlugRow(dc, y, it, i, 540, 516, TCut(dc, it.value, 19, 700, 100), last);
            Button(dc, 556, y + 8, 48, 40, NULL, B_N, IC_BACK, 18, 28, A_PLUGEV, i * 64 + 2);
            T(dc, 662, y + 35, it.value, 19, kText, 700, AL_MID, 100);
            Button(dc, 720, y + 8, 48, 40, NULL, B_N, IC_NEXT, 18, 28, A_PLUGEV, i * 64 + 3);
        } else if (!wcscmp(it.type, L"row")) {
            WRow(dc, y, it.label, sub, A_PLUGEV, i * 64, 776, last);
        } else if (!wcscmp(it.type, L"text")) {   // a tap: the keyboard; a secret shows only whether it is set
            WRow(dc, y, it.label, sub, A_PLUGEV, i * 64 + 4, 776, last);
            const wchar_t* shown = it.secret ? (it.value[0] ? L"••••••" : L"не задан") : it.value[0] ? it.value : L"—";
            T(dc, 732, y + 35, shown, 19, it.value[0] ? kText : kMuted, 700, AL_END, 380);   // (left of the row's arrow)
        } else {   // "value" (and anything unknown: shown as a value)
            bool d = PlugRow(dc, y, it, i, 520, 752, TCut(dc, it.value, 19, 700, 240), last);   // (all the row: its full text)
            T(dc, 760, y + 35, it.value, 19, d ? kInk : kText, 700, AL_END, 240);
        }
    }
    if (pages > 1) {
        wchar_t s[16];
        _snwprintf(s, 16, L"%d / %d", page + 1, pages);
        Button(dc, 600, 414, 56, 52, NULL, page ? B_N : B_DIS, IC_BACK, 15, 26, A_PLUGPAGE, -1);
        T(dc, 692, 446, s, 15, kMuted, 600, AL_MID);
        Button(dc, 728, 414, 56, 52, NULL, page + 1 < pages ? B_N : B_DIS, IC_NEXT, 15, 26, A_PLUGPAGE, 1);
    }
}

// A text field (type=text): typed on VestaHome's keyboard, sent as "event act=text value=..." on "Done" (nothing on
// "Cancel"). A secret one starts empty (its value is never shown, only whether one is set) and is typed as dots.
static int     s_plugTextP;
static wchar_t s_plugTextScr[24], s_plugTextId[24];

static void PlugTextOpen(const PlugScreen& sc, const PlugItem& it)
{
    s_plugTextP = s_plugCur;
    wcscpy(s_plugTextScr, sc.id);
    wcscpy(s_plugTextId, it.id);
    wcscpy(s_plugText, it.secret ? L"" : it.value);
    OpenKeysFor(s_plugText, 63, it.label, S_PLUGIN);
    s_keysSecret = it.secret;
}

static void PlugTextDone()
{
    if (s_plugTextP < 0 || s_plugTextP >= s_plugN)
        return;
    Plugin& p = s_plug[s_plugTextP];
    PlugScreen* sc = PlugScreenOf(p, s_plugTextScr);
    for (int i = 0; sc && i < sc->n; i++)
        if (!wcscmp(sc->it[i].id, s_plugTextId)) {
            PlugItem& it = sc->it[i];
            if (it.secret)
                wcscpy(it.value, s_plugText[0] ? L"1" : L"");
            else
                wcsncpy(it.value, s_plugText, 47);   // (shown at once; the add-on may set it back)
        }
    PlugSend(p, L"event\tscreen=%s\tid=%s\tact=text\tvalue=%s", s_plugTextScr, s_plugTextId, s_plugText);
    memset(s_plugText, 0, sizeof(s_plugText));
    memset(s_kbd.k.text, 0, sizeof(s_kbd.k.text));   // (a password not left in memory)
}

// The window of an item's full text (S_PLUGTEXT, over the add-on screen; plugscr.h): its label the title, its sub,
// its value (when it is text); closed by its cross or a tap beside it, back to the screen on the same page.
static wchar_t s_plugFullTitle[48], s_plugFullSub[128], s_plugFullValue[48];
static Scroll  s_plugFullList = { 0, 0, 160 };

static void PlugFullOpen(const PlugItem& it)
{
    wcscpy(s_plugFullTitle, it.label);
    wcscpy(s_plugFullSub, it.sub);
    wcscpy(s_plugFullValue, PlugValueIsText(it.type) ? it.value : L"");
    s_plugFullList.pos = 0;
    int under = s_plugStackN;   // (Go empties the add-on screens' stack: the window is over them, they stay)
    Go(S_PLUGTEXT, true);
    s_plugStackN = under;
}

static void ScrPlugText(HDC dc)
{
    LicItem items[2] = { { NULL, s_plugFullSub }, { s_plugFullValue, L"" } };
    int n = 0;
    if (s_plugFullSub[0])
        n++;
    if (s_plugFullValue[0])
        items[n++] = items[1];
    TextWindow(dc, s_plugFullTitle, items, n, s_plugFullList);
}

static void PlugEvent(int arg)   // a tap on an item of the screen shown
{
    PlugScreen* shown = PlugShown();
    if (!shown)
        return;
    Plugin& p = s_plug[s_plugCur];
    PlugScreen& sc = *shown;
    int i = arg / 64, what = arg % 64;
    if (i >= sc.n)
        return;
    PlugItem& it = sc.it[i];
    if (what == 5) {   // (VestaHome's own: nothing to the add-on)
        PlugFullOpen(it);
    } else if (what == 1) {   // the switch flips at once; the add-on may set it back
        it.value[0] = it.value[0] == L'1' ? L'0' : L'1';
        it.value[1] = 0;
        PlugSend(p, L"event\tscreen=%s\tid=%s\tact=toggle\tvalue=%c", sc.id, it.id, it.value[0]);
    } else if (what == 4) {
        PlugTextOpen(sc, it);
    } else if (what == 2 || what == 3) {
        PlugSend(p, L"event\tscreen=%s\tid=%s\tact=step\tvalue=%s", sc.id, it.id, what == 2 ? L"-1" : L"+1");
    } else if (what >= 8) {
        _snwprintf(it.value, 48, L"%d", what - 8);
        PlugSend(p, L"event\tscreen=%s\tid=%s\tact=seg\tvalue=%d", sc.id, it.id, what - 8);
    } else if (it.link[0]) {
        int s;
        if (PlugScreenOf(p, it.link, &s))
            PlugOpen(p, s);
        PlugSend(p, L"event\tscreen=%s\tid=%s\tact=tap", sc.id, it.id);
    } else {
        PlugSend(p, L"event\tscreen=%s\tid=%s\tact=tap", sc.id, it.id);
    }
}
