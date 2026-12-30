// vh_obdpage.inc - Settings -> Car -> "OBD2-адаптер" (the user 2026-12-30, the mockup VestaHome_extra/skin/
// make_obd_mockup.py): Bluetooth and Wi-Fi adapters on one page, the adapter found by itself (the paired devices',
// the networks' names: obdpage.h), two buttons at most, the adapter's answers under them. The search only inside
// "Сопряжение", with the phone let go. Included by home.cpp after vh_resume.inc (btowner's and Wi-Fi's steps).

enum { kObdSearchMs = 15000 };

static void ObdAddrSet(const char* addr)
{
    MultiByteToWideChar(CP_ACP, 0, addr, -1, s_obdAddr, 18);
    s_obdAddr[17] = 0;
    SaveCfg();
}

static ObdNames PairedNames(const BtState& bt)
{
    ObdNames l = { bt.pairedName[0], sizeof(bt.pairedName[0]), bt.paired < BT_PAIRED ? bt.paired : BT_PAIRED };
    return l;
}

// No adapter chosen, or the chosen one not paired any more: the paired one with an adapter's name
static void ObdAutoPick()
{
    BtState bt;
    if (!BtGet(&bt, NULL) || BtOwner() == BTO_OBD || s_obdFind != OBF_NONE)
        return;
    ObdNames l = PairedNames(bt);
    char a[18];
    ObdAddrA(a);
    int i = ObdNameNext(l, 0);
    if (i < 0 || BtObdListed(bt.pairedAddr[0], l.n, 18, a))
        return;
    ObdAddrSet(bt.pairedAddr[i]);
    VLog(L"obd: адаптер найден среди сопряжённых: %s", s_obdAddr);
}

static void ObdBtName(const BtState& bt, wchar_t* nm, int n)   // the chosen adapter's name
{
    char a[18];
    ObdAddrA(a);
    const char* name = "";
    for (int i = 0; i < s_obdFoundN; i++)
        if (!_stricmp(s_obdFound[i].addr, a))
            name = s_obdFound[i].name;
    for (int i = 0; i < bt.paired && i < BT_PAIRED; i++)
        if (!_stricmp(bt.pairedAddr[i], a))
            name = bt.pairedName[i];
    BtText(name, nm, n);
    if (!nm[0])
        wcscpy(nm, L"OBD2-адаптер");
}

// ---- "Сопряжение": the search, then the pairing (the connect follows by itself: BtOwnerTick)

static void ObdFindGo()
{
    s_obdFoundN = 0;
    s_obdMissed = false;
    s_obdEvSeen = BtShmGet() ? BtShmGet()->evSeq : -1;
    s_obdSearchTick = GetTickCount();
    s_obdFind = OBF_SEARCH;   // (first: no connect meanwhile)
    BtOwnerSet(BTO_OBD);      // the phone let go first (the search broke its link, HU 2026-11-03)
    BtOwnerTick();
    VLog(L"obd: ищу адаптер");
    BtCmd(BT_CMD_SEARCH);
}

static void ObdFindTake(int i)   // that device is the adapter: paired
{
    if (i < 0 || i >= s_obdFoundN)
        return;
    s_obdFind = OBF_NONE;
    s_obdPin = 0;
    ObdAddrSet(s_obdFound[i].addr);
    VLog(L"obd: выбран адаптер %s", s_obdAddr);
    BtOwnerSet(BTO_OBD);   // (its tries anew)
    ObdPairNow();
}

static void ObdBtCancel(const wchar_t* why)
{
    s_obdFind = OBF_NONE;
    s_obdMissed = false;
    s_obdPairTick = 0;
    BtFree(why);
}

static void ObdFindTick()   // once a second, before BtOwnerTick
{
    if (s_obdFind == OBF_NONE)
        return;
    if (s_screen != S_SET_OBD) {
        ObdBtCancel(L"поиск адаптера прерван");
        return;
    }
    if (s_obdFind != OBF_SEARCH || GetTickCount() - s_obdSearchTick < kObdSearchMs)
        return;
    ObdNames l = { s_obdFound[0].name, sizeof(s_obdFound[0]), s_obdFoundN };
    int i = ObdSearchPick(l);
    VLog(L"obd: поиск окончен, устройств %d%s", s_obdFoundN, i == OBS_CHOOSE ? L" - выбирает пользователь" : L"");
    if (i >= 0) {
        ObdFindTake(i);
    } else if (i == OBS_CHOOSE) {
        s_obdFind = OBF_CHOOSE;
    } else {
        ObdBtCancel(L"адаптер не найден");
        s_obdMissed = true;
    }
}

static void ObdBtConnect()
{
    s_obdMissed = false;
    BtState bt;
    bool phone = BtGet(&bt, NULL) && BtPhoneOn(bt);
    BtOwnerSet(BTO_OBD);
    if (phone) {   // the phone let go, the adapter 5 s later (BtOwnerTick)
        BtOwnerTick();
        return;
    }
    if (s_btoLastAct == BTA_NONE)   // the stack's own connects of the phone off all the same
        BtPhoneLetGo();
    BtObdConnectNow();
}

// ---- the Wi-Fi adapter's network

struct ObdNet { const wchar_t* ssid; int at; bool here, sure; };   // at: in the list (-1: not), here: the unit in it

static ObdNet ObdNetFind(const WifiInfo& w)
{
    ObdNet n = { L"", -1, false, false };
    bool on = w.state == WIFI_CONNECTED;
    n.here = n.sure = on && ObdNetOurs(w.ssid);
    for (int i = 0; i < w.count && !n.sure; i++)
        if (ObdNetOurs(w.nets[i].ssid)) {
            n.at = i;
            n.sure = true;
        }
    n.here = n.here || (on && !n.sure);   // (another name: the user joined it by hand)
    n.ssid = n.here ? w.ssid : n.at >= 0 ? w.nets[n.at].ssid : L"";
    return n;
}

static void ObdWifiConnect()   // its network joined when the unit is not there yet, the adapter by ObdWifiTick
{
    WifiInfo w;
    WifiGet(&w);
    ObdNet n = ObdNetFind(w);
    wcscpy(s_obdWifiNet, n.ssid);
    ObdWifiSet(true);
    if (!n.here)
        WifiTap(n.at);   // (a password: asked on the keyboard)
}

// Off: its open network forgotten - else the unit would join it before the phone's hotspot
static void ObdWifiOff()
{
    WifiInfo w;
    WifiGet(&w);
    ObdNet n = ObdNetFind(w);
    ObdWifiSet(false);
    for (int k = 0; n.sure && k < s_cfg.wifiCount; k++)
        if (!wcscmp(s_cfg.wifiSsid[k], n.ssid) && !s_cfg.wifiLocked[k] && !s_cfg.wifiPass[k][0]) {
            WifiKnownSet(n.ssid, NULL);
            break;
        }
}

// ---- the page

enum { OBT_NONE, OBT_PAIR, OBT_CONN, OBT_CANCEL, OBT_OFF, OBT_NETS };   // its buttons
struct ObdView {
    int            st;             // OPG_*
    wchar_t        title[48], status[64];
    const wchar_t* hint;
    COLORREF       c;
    int            btn[2];         // OBT_*, left to right
    int            mainBtn;        // the orange one (OBT_*)
    bool           connOff;        // "Подключить" shown but off
    bool           pairOff;        // "Сопряжение" too
};

static void ObdViewSet(ObdView* v, const wchar_t* status, const wchar_t* hint, COLORREF c, int left, int right, int mainBtn)
{
    wcsncpy(v->status, status, 63);
    v->status[63] = 0;
    v->hint = hint;
    v->c = c;
    v->btn[0] = left;
    v->btn[1] = right;
    v->mainBtn = mainBtn;
}

static void ObdBtSearchView(ObdView* v)   // OPG_SEARCH / CHOOSE / PAIRING
{
    wchar_t s[64];
    int left = (kObdSearchMs - (int)(GetTickCount() - s_obdSearchTick)) / 1000 + 1;
    _snwprintf(s, 64, L"Ищу адаптер… %d с", left > 0 ? left : 1);
    if (v->st != OPG_PAIRING)
        wcscpy(v->title, L"Сопряжение");
    ObdViewSet(v, v->st == OPG_SEARCH ? s : v->st == OPG_CHOOSE ? L"Найдено несколько устройств" : L"Сопрягаю…",
               v->st == OPG_SEARCH ? L"Адаптер в разъёме, зажигание включено" : L"Код 1234 или 0000 подставится сам",
               kOrange, OBT_NONE, OBT_CANCEL, OBT_NONE);
}

static void ObdBtView(ObdView* v, const BtState& bt)
{
    wchar_t s[64];
    ObdBtName(bt, v->title, 48);
    switch (v->st) {
    case OPG_OFF:
        wcscpy(v->title, L"Bluetooth выключен");
        ObdViewSet(v, L"Адаптер недоступен", L"Включите: «Настройки → Bluetooth»", kMuted, OBT_NONE, OBT_NONE, OBT_NONE);
        break;
    case OPG_NONE:
        wcscpy(v->title, L"Адаптера нет");
        ObdViewSet(v, s_obdMissed ? L"Рядом не найден" : L"Ещё не сопряжён",
                   L"Вставьте адаптер в разъём, включите зажигание и нажмите «Сопряжение»", kMuted, OBT_PAIR, OBT_CONN,
                   OBT_PAIR);
        v->connOff = true;
        break;
    case OPG_FOUND:
        ObdViewSet(v, s_obdMissed ? L"Рядом не найден" : L"Адаптер найден",
                   s_obdMissed ? L"Проверьте, что адаптер в разъёме и зажигание включено"
                               : L"Зажигание должно быть включено",
                   s_obdMissed ? kMuted : kOrange, OBT_PAIR, OBT_CONN, OBT_CONN);
        break;
    case OPG_CONNECTING:
        if (s_btoTries < 1)   // (its turn comes once the phone is let go)
            wcscpy(s, BtPhoneOn(bt) ? L"Отключаю телефон…" : L"Подключаю…");
        else
            _snwprintf(s, 64, L"Подключаю… попытка %d из %d", s_btoTries > kBtoObdTries ? kBtoObdTries : s_btoTries,
                       kBtoObdTries);
        ObdViewSet(v, s, L"Зажигание должно быть включено", kOrange, OBT_NONE, OBT_CANCEL, OBT_NONE);
        break;
    case OPG_ON:
        ObdViewSet(v, L"Подключён", L"", kOk, OBT_NONE, OBT_OFF, OBT_NONE);
        break;
    case OPG_FAILED:
        ObdViewSet(v, L"Не отвечает", L"Проверьте, что адаптер в разъёме и зажигание включено", kStop, OBT_PAIR,
                   OBT_CONN, OBT_CONN);
        break;
    default:
        ObdBtSearchView(v);
    }
}

static void ObdWifiView(ObdView* v, const WifiInfo& w, const ObdNet& n)
{
    wcsncpy(v->title, n.ssid[0] ? n.ssid : L"Сеть адаптера", 47);
    v->title[47] = 0;
    switch (v->st) {
    case OPG_OFF:
        wcscpy(v->title, w.state == WIFI_OFF ? L"Wi-Fi выключен" : L"Wi-Fi недоступен");
        ObdViewSet(v, L"Адаптер недоступен", WifiHung() ? L"Wi-Fi завис - нужна перезагрузка ГУ"
                                                       : L"Включите: «Настройки → Wi-Fi»", kMuted, OBT_NONE, OBT_NETS, OBT_NONE);
        break;
    case OPG_NONE:
        wcscpy(v->title, L"Сети адаптера нет");
        ObdViewSet(v, L"Рядом не найдена", L"Вставьте адаптер и включите зажигание. Обычно сеть зовётся WiFi_OBDII",
                   kMuted, OBT_NETS, OBT_CONN, OBT_NONE);
        v->connOff = true;
        break;
    case OPG_FOUND:
        ObdViewSet(v, n.sure ? L"Сеть адаптера найдена" : L"ГУ в этой сети",
                   n.sure ? L"Интернета по Wi-Fi в это время не будет" : L"Если это сеть адаптера, нажмите «Подключить»",
                   n.sure ? kOrange : kMuted, OBT_NETS, OBT_CONN, n.sure ? OBT_CONN : OBT_NONE);
        break;
    case OPG_NET:
        ObdViewSet(v, n.at >= 0 ? L"Подключаюсь к сети…" : L"Жду сеть адаптера", L"Зажигание должно быть включено",
                   kOrange, OBT_NETS, OBT_OFF, OBT_NONE);
        break;
    case OPG_CONNECTING:
        ObdViewSet(v, L"Подключаю адаптер…", L"Зажигание должно быть включено", kOrange, OBT_NONE, OBT_OFF, OBT_NONE);
        break;
    case OPG_ON:
        ObdViewSet(v, L"Подключён", L"", kOk, OBT_NONE, OBT_OFF, OBT_NONE);
        break;
    default:
        ObdViewSet(v, L"Не отвечает, пробую снова", L"Проверьте, что это сеть адаптера и зажигание включено", kStop,
                   OBT_NETS, OBT_OFF, OBT_NONE);
    }
}

static void ObdBtLook(ObdView* v, const ObdInfo& o)
{
    BtState bt;
    memset(&bt, 0, sizeof(bt));
    ObdPageIn in;
    in.up = BtGet(&bt, NULL) && BtPowerState() == BT_POW_ON;
    in.mine = !ObdOverTcp();
    in.obd = o.state;
    in.find = s_obdFind;
    in.pairing = s_obdPairTick && GetTickCount() - s_obdPairTick < 30000;
    in.found = s_obdAddr[0] != 0;
    in.want = BtOwner() == BTO_OBD;
    in.net = true;
    in.failed = s_obdGaveUp;
    in.phone = in.up && BtPhoneOn(bt);
    v->st = ObdPageState(in);
    ObdBtView(v, bt);
    if (ObdPhoneInWay(in, v->st)) {
        v->connOff = v->pairOff = true;
        v->hint = L"Подключён телефон. Отключите его: «Настройки → Bluetooth»";
    }
}

static void ObdWifiLook(ObdView* v, const ObdInfo& o)
{
    WifiInfo w;
    WifiGet(&w);
    ObdNet n = ObdNetFind(w);
    ObdPageIn in;
    in.up = w.state >= WIFI_DISCONNECTED && !WifiHung();
    in.mine = ObdOverTcp();
    in.obd = o.state;
    in.find = OBF_NONE;
    in.pairing = false;
    in.found = n.ssid[0] != 0;
    in.want = s_cfg.obdWifi;
    in.net = s_obdWifiIn;
    in.failed = s_obdWifiFailed;
    in.phone = false;
    v->st = ObdPageState(in);
    ObdWifiView(v, w, n);
}

static void ObdLook(bool wifi, const ObdInfo& o, ObdView* v)
{
    memset(v, 0, sizeof(*v));
    if (wifi)
        ObdWifiLook(v, o);
    else
        ObdBtLook(v, o);
}

static void ObdRowText(wchar_t* s, int n)   // Settings -> Car: the row's second line
{
    ObdInfo o;
    ObdGet(&o);
    ObdView v;
    ObdLook(s_cfg.obdWifi, o, &v);
    if (v.st == OPG_NONE || v.st == OPG_OFF)
        wcsncpy(s, L"Bluetooth или Wi-Fi", n);
    else if (v.st == OPG_FOUND)
        wcsncpy(s, L"не подключён", n);
    else
        _snwprintf(s, n, L"%s · %s", v.title, v.status);
    s[n - 1] = 0;
}

static void ObdBtn(HDC dc, int x, int y, int which, const ObdView& v)
{
    static const struct { const wchar_t* label; Action a; int arg; } kB[] = {
        { L"", A_NONE, 0 }, { L"Сопряжение", A_OBDPAIR, 0 }, { L"Подключить", A_OBDCONN, 1 }, { L"Отмена", A_OBDCONN, 0 },
        { L"Отключить", A_OBDCONN, 0 }, { L"Другая сеть", A_SCREEN, S_SET_WIFI } };
    if (which == OBT_NONE)
        return;
    bool off = (which == OBT_CONN && v.connOff) || (which == OBT_PAIR && v.pairOff);
    Button(dc, x, y, 156, 48, kB[which].label, off ? B_DIS : which == v.mainBtn ? B_PRI : B_N, IC_NONE, 16, 0,
           off ? A_NONE : kB[which].a, kB[which].arg);
}

static void ObdValues(HDC dc, const ObdInfo& o)   // connected: what the car says
{
    wchar_t v[4][16];
    static const wchar_t* const kUnit[4] = { L"об/мин", L"км/ч", L"°C мотор", L"В" };
    _snwprintf(v[0], 16, o.rpm >= 0 ? L"%d" : L"—", o.rpm);
    _snwprintf(v[1], 16, o.speed >= 0 ? L"%d" : L"—", o.speed);
    _snwprintf(v[2], 16, o.coolant != -1 ? L"%d" : L"—", o.coolant);
    _snwprintf(v[3], 16, L"%s", o.volt[0] ? o.volt : L"—");
    v[3][wcscspn(v[3], L"Vv")] = 0;   // ("14.1V")
    for (int i = 0; i < 4; i++) {
        int x = 42 + i * 184;
        v[i][15] = 0;
        T(dc, x, 237, v[i], 22, kText, 700);
        T(dc, x + TextWidth(dc, v[i], 22, 700) + 6, 237, kUnit[i], 15, kMuted, 400);
    }
}

static void ObdAnswers(HDC dc, const ObdInfo& o)   // the log: the question, its answer
{
    for (int i = 0; i < kObdLines; i++) {
        int y = 308 + i * 20;
        const wchar_t* sep = wcsstr(o.lines[i], L" → ");
        if (!sep || sep - o.lines[i] > 8) {
            T(dc, 42, y, o.lines[i], 15, kMuted, 400, AL_START, 726);
            continue;
        }
        wchar_t q[12];
        wcsncpy(q, o.lines[i], sep - o.lines[i]);
        q[sep - o.lines[i]] = 0;
        T(dc, 42, y, q, 15, kDim, 400);
        T(dc, 122, y, sep + 3, 15, wcsstr(sep, L"(нет ответа)") ? kStop : kMuted, 400, AL_START, 646);
    }
}

static void ObdFoundList(HDC dc)   // OPG_CHOOSE: up to six devices
{
    wchar_t nm[48];
    for (int i = 0; i < s_obdFoundN; i++) {
        BtText(s_obdFound[i].name[0] ? s_obdFound[i].name : s_obdFound[i].addr, nm, 48);
        Button(dc, 32 + i % 3 * 248, 298 + i / 3 * 48, 240, 42, nm, B_N, IC_NONE, 16, 0, A_OBDPICK, i);
    }
}

static void ObdPageOpened(bool wifi)   // the page opened or its kind changed: the lists asked anew
{
    ObdInfo o;
    ObdGet(&o);
    s_obdMissed = false;
    if (wifi)
        WifiScan();
    else if (o.state != OBD_CONNECTING && s_obdFind == OBF_NONE)
        BtCmd(BT_CMD_LISTPAIRED);
}

static bool ObdPageKind()   // Bluetooth / Wi-Fi: the one in use at the opening, then as the user turned it
{
    static DWORD s_seen;
    static int s_was = -1;
    if (s_seen != s_screenTick) {
        s_seen = s_screenTick;
        s_was = -1;
        if (s_cfg.obdWifi || BtOwner() == BTO_OBD)
            s_seg[G_OBDKIND] = s_cfg.obdWifi;
    }
    if (s_was != s_seg[G_OBDKIND]) {
        s_was = s_seg[G_OBDKIND];
        ObdPageOpened(s_was == 1);
    }
    return s_was == 1;
}

static void ScrSetObd(HDC dc)
{
    static const wchar_t* const kKinds[2] = { L"Bluetooth", L"Wi-Fi" };
    Settings(dc, S_SET_OBD, false);
    bool wifi = ObdPageKind();
    if (!wifi)
        ObdAutoPick();
    ObdInfo o;
    ObdGet(&o);
    ObdView v;
    ObdLook(wifi, o, &v);
    Panel(dc, 16, 64, 768, 188, 20);
    T(dc, 42, 100, L"Тип адаптера", 18, kText, 400);
    Seg(dc, 508, 74, 260, 40, kKinds, 2, G_OBDKIND, 15);
    Sep(dc, kSetL, 122, kSetR - kSetL);
    Disc(dc, 74, 172, 32, Mix(v.c, kPanel, 56));
    Ico(dc, wifi ? IC_WIFI : IC_BT, 57, 155, 34, v.c);
    int right = 768 - (v.btn[0] != OBT_NONE ? 328 : v.btn[1] != OBT_NONE ? 164 : 0);
    T(dc, 122, 167, v.title, 23, kText, 700, AL_START, right - 126);
    T(dc, 122, 193, v.status, 16, v.c, 700, AL_START, right - 126);
    ObdBtn(dc, 448, 148, v.btn[0], v);
    ObdBtn(dc, 612, 148, v.btn[1], v);
    if (v.st == OPG_ON)
        ObdValues(dc, o);
    else
        T(dc, 42, 234, v.hint, 16, kMuted, 400, AL_START, 726);
    Panel(dc, 16, 260, 768, 140, 20);
    T(dc, 42, 284, v.st == OPG_CHOOSE ? L"Выберите адаптер" : L"Ответы адаптера", 15, kMuted, 700);
    if (wifi) {   // its address: found by itself, typed when it is another one
        bool down = Zone(520, 262, 256, 30, A_KEYS, K_OBDWIFI);
        T(dc, 734, 284, s_cfg.obdWifiAddr, 15, down ? kOrange : kMuted, 400, AL_END);
        Ico(dc, IC_EDIT, 743, 269, 20, down ? kOrange : kMuted);
    }
    if (v.st == OPG_CHOOSE)
        ObdFoundList(dc);
    else
        ObdAnswers(dc, o);
}

static void ObdConnPress(bool on)   // "Подключить" / "Отмена", "Отключить", of the page's kind
{
    if (s_seg[G_OBDKIND] == 1)
        on ? ObdWifiConnect() : ObdWifiOff();
    else if (on)
        ObdBtConnect();
    else
        ObdBtCancel(L"OBD отключён");
}
