// vh_resume.inc - part of home.cpp (included there, in order): resume after a restart, navigation.

// ---- the screen and the source come back after a restart (the unit off and on): the screen as it was (its
// section's main one: a settings page -> Settings), and what played - the radio (the MCU's source), our music
// (the last track), Bluetooth (the phone: when it connects, its music becomes the source and plays). Remembered
// in the ini at most once a minute (CfgSoon), so going round the screens doesn't wear the flash.
static const struct { Screen s; const wchar_t* key; } kUiScreens[] = {
    { S_HOME, L"home" }, { S_RADIO, L"radio" }, { S_AUDIO, L"music" }, { S_NETRADIO, L"netradio" },
    { S_AUDIO_BT, L"bt" }, { S_AUX, L"aux" }, { S_VIDEO, L"video" }, { S_PHOTO, L"photo" }, { S_PHONE, L"phone" },
    { S_APPS, L"apps" }, { S_SETTINGS, L"settings" } };
static DWORD s_bootTick;

static const wchar_t* UiScreenKey()
{
    Screen root = s_histLen ? s_hist[0] : s_screen;
    if (Section(root) == 5)
        root = S_SETTINGS;
    for (int i = 0; i < (int)(sizeof(kUiScreens) / sizeof(kUiScreens[0])); i++)
        if (kUiScreens[i].s == root)
            return kUiScreens[i].key;
    return NULL;   // not a main screen (a player, a call): the last main one stays
}

// What plays now: "music" (ours), "net" (the internet radio), "radio", "bt", "" (another source: the shell's);
// NULL - not known yet.
static const wchar_t* UiSourceKey()
{
    if (s_netOn)
        return L"net";
    if (PlayerPlaying())
        return L"music";
    int vol, mute, src;
    if (!VolGet(&vol, &mute, &src) || src < 0)
        return NULL;
    return src == 0 ? L"radio" : src == 9 ? L"bt" : src == s_auxSrc ? L"aux" : L"";
}

// The start's screen (the user, 2026-10-21): the settings and the programs -> the main screen; the music, video
// and photo browsers -> the player / viewer of the file last played or viewed if it is still there, otherwise the
// main screen; the rest as they were. The file is opened before the first frame (ResumeMedia, after the photos'
// part): the video "parked" (it opens when its screen is in front, VidSync), the photo in the viewer.
static int s_resumeMedia;   // 0 none, 1 the video, 2 the photo
static void ResumeMedia();

static bool FileThere(const wchar_t* dir, const wchar_t* file)
{
    if (!dir[0] || !file[0])
        return false;
    wchar_t p[MAX_PATH];
    _snwprintf(p, MAX_PATH, L"%s%s", dir, file);
    p[MAX_PATH - 1] = 0;
    return GetFileAttributes(p) != 0xFFFFFFFF;
}

static void ResumeScreen()   // at the start
{
    s_mediaLast = !wcscmp(s_cfg.uiSource, L"net") ? 2 : 1;
    Screen s = S_NONE;
    for (int i = 0; i < (int)(sizeof(kUiScreens) / sizeof(kUiScreens[0])); i++)   // the media's tab (ui.media)
        if (!wcscmp(kUiScreens[i].key, s_cfg.uiMedia) && Section(kUiScreens[i].s) == 2)
            s_media = kUiScreens[i].s;
    for (int i = 0; i < (int)(sizeof(kUiScreens) / sizeof(kUiScreens[0])); i++)
        if (!wcscmp(kUiScreens[i].key, s_cfg.uiScreen))
            s = kUiScreens[i].s;
    if (s == S_NONE)
        return;
    Screen over = S_NONE;   // a player opened over its browser
    if (s == S_SETTINGS || s == S_APPS)
        s = S_HOME;
    else if (s == S_AUDIO && !FileThere(s_cfg.musicDir, s_cfg.musicFile))
        s = S_HOME;   // (S_AUDIO is the music's player)
    else if (s == S_VIDEO) {
        if (FileThere(s_cfg.videoDir, s_cfg.videoFile)) {
            over = S_VIDEO_PLAY;
            s_resumeMedia = 1;
        } else {
            s = S_HOME;
        }
    } else if (s == S_PHOTO) {
        if (FileThere(s_cfg.photoDir, s_cfg.photoFile)) {
            over = S_PHOTO_VIEW;
            s_resumeMedia = 2;
        } else {
            s = S_HOME;
        }
    }
    s_screen = s;
    s_screenTick = GetTickCount();
    if (Section(s_screen) == 2)
        s_media = s_screen;
    if (over != S_NONE) {
        Go(over, true);
        ResumeMedia();
    }
    VLog(L"запуск: экран «%s» -> %d", s_cfg.uiScreen, (int)s_screen);
}

// The volume at the start: no louder than 10 (the user, 2026-10-19: the shell's scale 0..30, comfortable 5..15).
// The shell's volume window sets its "default" volume with SPApi_SendRadioAudioVolData(0, v) (CAudioVolumeDlg::
// OnTimerDefaultSlot, Ghidra 2026-10-19; beside it UpdateStartedVol - the volume at power-on); whether it moves
// the volume playing now or only the next start's is to be seen on the unit: the volume the MCU reports after it
// goes to the log. Once, 10 s after the start (the MCU's link up); then again at 15 s only to log the result.

static void StartVolumeTick()
{
    static int s_step;   // 0 waiting, 1 sent, 2 done
    DWORD el = GetTickCount() - s_bootTick;
    int vol, mute, src;
    if (s_step == 0 && el >= 10000) {
        s_step = 2;
        NaviVolSend(L"запуск");
        if (s_cfg.startMax > 0 && VolGet(&vol, &mute, &src) && vol > s_cfg.startMax) {   // (Sound -> Volume)
            McuSend3("SPApi_SendRadioAudioVolData", 0, s_cfg.startMax, 0);
            VLog(L"запуск: громкость %d > %d - SendRadioAudioVolData(0, %d)", vol, s_cfg.startMax, s_cfg.startMax);
            s_step = 1;
        }
    } else if (s_step == 1 && el >= 15000) {
        s_step = 2;
        bool have = VolGet(&vol, &mute, &src);
        VLog(L"запуск: громкость после команды - %d (MCU %s)", have ? vol : -1,
             have && vol <= s_cfg.startMax ? L"убавил сейчас" : L"сейчас не убавил: возможно, только при следующем включении");
    }
}

// ---- Bluetooth for one device (btowner.h): the phone or the OBD adapter, remembered (bt.owner); the adapter's
// owner: the phone let go and the stack's own connects off (the proxy's BT_CMD_PHONE), the adapter connected.
static int   s_btoLastAct = BTA_NONE, s_btoTries;
static DWORD s_btoActTick;
static bool  s_btoLetGo;       // we let the phone go (BT_CMD_PHONE "0"): connected by us when it is the phone's again
static DWORD s_btoObdGoneTick; // the adapter's link closed then (0: not closed)
static bool  s_btoFree;        // the adapter done with, the phone not asked back (BtFree)
static bool  s_btoRestarted;   // since the owner was set: Bluetooth restarted,
static int   s_btoRepairs;     // the adapter paired by us (times)
static DWORD s_btoListTick;    // the stack's paired list asked then (0: not yet)
static DWORD s_btoHfTick;      // the phone's handsfree "connecting" with no link since then (0: not)
static int   s_btRestart;      // Bluetooth's restart (BTA_BT_RESTART): 0 none, 1 off asked, 2 on asked
static DWORD s_btRestartTick;

static void BtPhoneLetGo()   // the phone disconnected, the stack's own connects off (the proxy)
{
    BtCmdText(BT_CMD_PHONE, L"0");
    s_btoLetGo = true;
}

static bool BtPhoneOn(const BtState& bt)   // handsfree, music or internet connected (btowner.h BtPhoneLinked)
{
    return BtPhoneLinked(bt.hf, bt.av, bt.pan == BT_PAN_ONLINE || bt.pan == BT_PAN_CONNECTING);
}

static void ObdWifiApply(bool on);

static void BtOwnerSet(int owner)   // the user's choice: a phone or the adapter connected by hand
{
    int act = BtUseSettle(BU_OWNER, s_cfg.netMode, owner, s_cfg.obdWifi);   // (netmode.h: the other two made whole)
    if (act & BUA_OBDWIFI_OFF)   // (one adapter: the Bluetooth one chosen - the Wi-Fi one off)
        ObdWifiApply(false);
    s_btoTries = 0;
    s_btoRestarted = s_obdKeyLost = s_obdGaveUp = false;
    s_btoRepairs = 0;
    s_btoFree = false;
    if (owner == s_cfg.btOwner)
        return;
    s_cfg.btOwner = owner;
    s_btoLastAct = BTA_NONE;
    SaveCfg();
    VLog(L"bt: Bluetooth отдан %s", owner == BTO_OBD ? L"OBD-адаптеру (телефон отключаю)" : L"телефону");
    if (owner == BTO_PHONE) {
        if (!ObdOverTcp())   // (the Wi-Fi adapter's link is not Bluetooth's)
            ObdStop();
        BtCmdText(BT_CMD_PHONE, L"1");   // the stack's connects as they were
    }
    if (act & BUA_NET_WIFI)
        NetModeApply(NM_WIFI, L"Bluetooth у OBD-адаптера - BT-модема нет");
}

static void BtOwnerTick();
static void ObdAutoPick();   // (vh_obdpage.inc)

// Settings -> Bluetooth -> "Bluetooth для" (the user 2026-12-03: a clear switch): the phone - the adapter let go,
// the phone connected once the adapter's link is closed; the adapter - the phone let go, the adapter connected
static void BtOwnerChoose(int owner)
{
    if (owner == BTO_PHONE && (s_cfg.btOwner != BTO_PHONE || s_btoFree)) {
        BtPhoneBack(L"выбран телефон");
    } else if (owner == BTO_OBD) {
        ObdAutoPick();
        if (!s_obdAddr[0]) {   // no adapter yet: its page, to pair one
            Go(S_SET_OBD, true);
            return;
        }
        BtOwnerSet(BTO_OBD);
        BtOwnerTick();
    }
}

// Bluetooth to the phone: the last one connected again by BtOwnerTick once the adapter's link is closed (the user
// 2026-11-29: connected at once, while the adapter's link was still closing, the phone did not come until a reboot)
static void BtPhoneBack(const wchar_t* why)
{
    VLog(L"bt: %s - Bluetooth телефону (подключу его, когда связь с адаптером закроется)", why);
    s_btoLetGo = true;
    BtOwnerSet(BTO_PHONE);
}

// The adapter not found, not answering, cancelled or disconnected: Bluetooth free for anyone, the phone not connected
// by us (the user 2026-12-30: "автоматом не надо возвращать телефон") - by its button or by the phone itself
static void BtFree(const wchar_t* why)
{
    VLog(L"bt: %s - Bluetooth свободен, телефон сам не подключаю", why);
    s_btoLetGo = false;
    BtOwnerSet(BTO_PHONE);
    s_btoFree = true;
}

// The adapter paired with its PIN (the page's "Сопряжение", or the adapter's key lost: BTA_OBD_PAIR); no connect
// meanwhile (s_obdPairTick)
static int  s_obdPairStep;   // BOP_* (btowner.h)
static LONG s_obdPairSeq;    // its command

static void ObdPairSend()
{
    wchar_t t[40];
    _snwprintf(t, 40, L"%s %S", s_obdAddr, kObdPins[s_obdPin]);
    t[39] = 0;
    VLog(L"obd: сопряжение %s", t);
    s_obdPairTick = GetTickCount();
    BtCmdText(BT_CMD_PAIR, t);
}

static void ObdPairNow()
{
    ObdPairSend();
    BtShm* b = BtShmGet();
    s_obdPairSeq = b ? b->cmdSeq : 0;
    s_obdPairStep = b ? BOP_ASKED : BOP_NONE;
}

static void ObdPairTick()   // once a second: paired already, the stack says - removed, then paired anew
{
    BtShm* b = s_obdPairStep != BOP_NONE ? BtShmGet() : NULL;
    if (!b)
        return;
    LONG ahead = (LONG)((DWORD)b->cmdDone - (DWORD)s_obdPairSeq);   // (> 0: a later command's result is there)
    int step = BtObdPairNext(s_obdPairStep, ahead >= 0, ahead ? 0 : b->cmdResult);
    if (step == s_obdPairStep)
        return;
    s_obdPairStep = step;
    if (step == BOP_REMOVE) {
        VLog(L"obd: стек считает адаптер уже сопряжённым - удаляю старое сопряжение %s", s_obdAddr);
        s_obdPairTick = GetTickCount();
        BtCmdText(BT_CMD_UNPAIR, s_obdAddr);
    } else if (step == BOP_AGAIN) {
        ObdPairSend();
    }
    s_obdPairSeq = b->cmdSeq;
}

static void ObdAddrA(char* a)   // 18
{
    WideCharToMultiByte(CP_ACP, 0, s_obdAddr, -1, a, 18, NULL, NULL);
    a[17] = 0;
}

// The adapter refuses the link and the stack's paired list (asked 2 s after the phone was let go) has not got it:
// never paired; has it: the key kept is of no use (VL17 2026-12-25)
static void ObdPairedLook(const BtState& bt, BtOwnerIn* in)
{
    char a[18];
    ObdAddrA(a);
    bool known = s_btoListTick && GetTickCount() - s_btoListTick >= 3000;
    in->unpaired = BtObdUnpaired(ObdRefused(), known, bt.pairedAddr[0], bt.paired < BT_PAIRED ? bt.paired : BT_PAIRED,
                                 18, a);
    in->stale = ObdRefused() && known && !in->unpaired;
}

static void BtObdConnectNow()
{
    char a[18];
    ObdAddrA(a);
    s_btoTries++;
    s_btoLastAct = BTA_OBD_CONNECT;
    s_btoActTick = GetTickCount();
    VLog(L"obd: подключаю %S (попытка %d)", a, s_btoTries);
    ObdConnect(a);
}

// Bluetooth off / on (Settings -> Bluetooth; the proxy's BT_CMD_POWER, its own thread - off takes up to ~10 s)
static int BtPowerState();

static void BtPowerSet(bool on)   // the user's switch: kept (bt.power), then the stack
{
    int pw = BtPowerState();
    if (pw == BT_POW_GOING_OFF || pw == BT_POW_GOING_ON)
        return;
    s_cfg.btPower = on;
    SaveCfg();
    VLog(L"bt: Bluetooth %s", on ? L"включаю" : L"выключаю");
    BtCmdText(BT_CMD_POWER, on ? L"1" : L"0");
}

static void BtPowerTick(const BtState& bt)   // the start: as it was left (VestaStub starts the stack always)
{
    static bool s_done;
    if (s_done)
        return;
    int pw = BtPowerState();
    if (pw == BT_POW_OFF || (pw == BT_POW_ON && bt.ready)) {
        s_done = true;
        if (s_cfg.btPower != (pw == BT_POW_ON)) {
            VLog(L"bt: в настройках Bluetooth %s - %s", s_cfg.btPower ? L"включён" : L"выключен",
                 s_cfg.btPower ? L"включаю" : L"выключаю");
            BtCmdText(BT_CMD_POWER, s_cfg.btPower ? L"1" : L"0");
        }
    }
}

// Bluetooth off and on (btowner.h BTA_BT_RESTART; the HU 2026-12-02): not the user's switch (bt.power kept); the
// owner's steps wait meanwhile, then begin anew (the phone let go again for the adapter; the stack's own connect of the
// phone first). Up to a minute.
static void BtRestartBegin(const wchar_t* why)
{
    VLog(L"bt: перезапуск Bluetooth (выкл. и вкл.): %s", why);
    s_btoRestarted = true;
    s_btRestart = 1;
    s_btRestartTick = GetTickCount();
    BtCmdText(BT_CMD_POWER, L"0");
}

static bool BtRestartTick()   // true while it runs
{
    if (!s_btRestart)
        return false;
    int pw = BtPowerState();
    DWORD now = GetTickCount();
    if (s_btRestart == 1 && pw == BT_POW_OFF) {
        VLog(L"bt: перезапуск: выключен за %u с - включаю", (unsigned)((now - s_btRestartTick) / 1000));
        s_btRestart = 2;
        BtCmdText(BT_CMD_POWER, L"1");
    } else if (s_btRestart == 2 && pw == BT_POW_ON) {
        VLog(L"bt: перезапуск: включён (всего %u с)", (unsigned)((now - s_btRestartTick) / 1000));
        s_btRestart = 0;
        s_btoLastAct = BTA_NONE;   // (the adapter's: the phone let go again)
        if (s_cfg.btOwner == BTO_PHONE) {   // (the phone's: the stack's own connect first, ours 10 s on)
            s_btoTries = 0;
            s_btoLastAct = BTA_PHONE_CONNECT;
        }
        s_btoActTick = now;
    } else if (now - s_btRestartTick > 60000) {
        VLog(L"bt: перезапуск не закончился за 60 с (состояние %d)%s", pw, pw == BT_POW_OFF ? L" - включаю" : L"");
        if (pw == BT_POW_OFF)
            BtCmdText(BT_CMD_POWER, L"1");
        s_btRestart = 0;
    }
    return s_btRestart != 0;
}

// Wi-Fi and Bluetooth side by side (coex.h): the joined network's channel to the proxy (Bluetooth keeps off it), and
// a Wi-Fi without a link restarted 10 s after Bluetooth's off (the users 2026-11-28: Wi-Fi only after a reboot)
static void CoexTick()
{
    static Coex s_coex;
    static bool s_init;
    if (!s_init) {
        CoexInit(&s_coex);
        s_init = true;
    }
    WifiInfo w;
    WifiGet(&w);
    int pw = BtPowerState(), ch = 0;
    // (our own restart's off is not the user's: the Wi-Fi left alone)
    int act = CoexStep(&s_coex, pw == BT_POW_ON, pw == BT_POW_OFF && !s_btRestart, &w, s_cfg.wifiOn, GetTickCount(), &ch);
    if (act & CX_AFH) {
        wchar_t t[8];
        _snwprintf(t, 8, L"%d", ch);
        t[7] = 0;
        VLog(ch ? L"bt: Bluetooth обходит канал Wi-Fi %d" : L"bt: Bluetooth на всех каналах (Wi-Fi без связи)", ch);
        BtCmdText(BT_CMD_AFH, t);
    }
    if ((act & CX_KICK) && WifiHung()) {   // (a hung WZC: a restart only adds its 30 s off - the research 2026-12-01)
        VLog(L"wifi: Bluetooth выключен 10 с, Wi-Fi без связи, но служба Wi-Fi зависла - не перезапускаю");
    } else if (act & CX_KICK) {
        VLog(L"wifi: Bluetooth выключен 10 с, а Wi-Fi без связи - перезапускаю");
        WifiEnable(false);
        WifiEnable(true);
    }
    if (act & CX_FINE)
        VLog(L"wifi: Bluetooth выключен 10 с, Wi-Fi не трогаю (состояние %d)", w.state);
}

static DWORD s_btOnAgain;   // the phone let go by its button: the stack's own connects back on then (BtPhoneOff)

// The phone let go by the user's button (Settings -> Bluetooth, the paired list; the user 2026-12-01): its music,
// calls and internet off (the proxy's BT_CMD_PHONE "0" - the stack's own connects off, so it does not come right
// back); those connects on again 5 s later (BtOwnerTick), or they would stay off at the next power-on
static void BtPhoneOff()
{
    BtCmdText(BT_CMD_PHONE, L"0");
    s_btOnAgain = GetTickCount() | 1;
    wcscpy(s_status, L"телефон отключён");
    VLog(L"телефон: отключён кнопкой");
}

static void BtPhoneTo(const char* addr)   // a paired phone connected by its button
{
    wchar_t t[20];
    MultiByteToWideChar(CP_ACP, 0, addr, -1, t, 20);
    t[19] = 0;
    s_btoLetGo = s_btoLetGo || s_btoFree;   // (after the adapter: asked again by BtOwnerTick when it does not come)
    BtOwnerSet(BTO_PHONE);
    if (s_btOnAgain) {
        BtCmdText(BT_CMD_PHONE, L"1");
        s_btOnAgain = 0;
    }
    BtCmdText(BT_CMD_CONNECT, t);
    wcscpy(s_status, L"подключаю телефон…");
    VLog(L"телефон: подключить %s (кнопка в сопряжённых)", t);
}

static void BtOwnerTick()   // once a second, 10 s on from the start
{
    if (s_btOnAgain && GetTickCount() - s_btOnAgain >= 5000) {
        BtCmdText(BT_CMD_PHONE, L"1");
        s_btOnAgain = 0;
    }
    BtState bt;
    if (GetTickCount() - s_bootTick < 10000 || !BtGet(&bt, NULL))
        return;
    BtPowerTick(bt);
    CoexTick();
    if (BtRestartTick())
        return;
    if (!kObdOn && s_cfg.btOwner == BTO_OBD)
        BtPhoneBack(L"OBD отключён в этой версии");
    ObdInfo o;
    ObdGet(&o);
    if (o.state == OBD_ON && s_cfg.btOwner == BTO_OBD) {
        s_btoTries = 0;
        s_obdKeyLost = false;
    }
    DWORD now = GetTickCount();
    bool gone = ObdGone();
    if (!gone) {
        s_btoObdGoneTick = 0;
    } else if (!s_btoObdGoneTick) {
        s_btoObdGoneTick = now | 1;
        if (s_btoLetGo && s_cfg.btOwner == BTO_PHONE)
            VLog(L"bt: связь с OBD-адаптером закрыта - телефон через %d с", kBtoSettleMs / 1000);
    }
    BtOwnerIn in;
    in.owner = s_cfg.btOwner;
    in.phone = BtPhoneOn(bt);
    bool tcp = ObdOverTcp();   // (the Wi-Fi adapter's link: Bluetooth is the phone's meanwhile)
    in.obdBusy = !tcp && (o.state == OBD_CONNECTING || o.state == OBD_ON) && !ObdStopping();
    in.obdGone = gone || tcp;
    in.sinceObd = gone ? now - s_btoObdGoneTick : tcp ? 0x7FFFFFFF : 0;
    if (in.phone && in.owner == BTO_PHONE && s_btoLetGo) {
        VLog(L"bt: телефон снова подключён");
        s_btoLetGo = false;
    }
    in.letGo = s_btoLetGo;
    in.obdAddr = s_obdAddr[0] != 0;
    bool pairing = s_obdPairTick && now - s_obdPairTick < 30000;
    if (pairing && s_btoLastAct == BTA_OBD_PAIR)   // (the connect: kBtoObdWaitMs after the pairing's end, the list anew by then)
        s_btoActTick = now;
    in.hold = s_obdFind != OBF_NONE || (s_obdEvSeen >= 0 && now - s_obdSearchTick < 15000) || pairing ||
              (s_pnPairTick && now - s_pnPairTick < 30000);
    in.lastAct = s_btoLastAct;
    in.sinceAct = now - s_btoActTick;
    in.tries = s_btoTries;
    if (bt.hf != 1 || in.phone)   // (the handsfree "connecting" with no link: since when)
        s_btoHfTick = 0;
    else if (!s_btoHfTick)
        s_btoHfTick = now | 1;
    in.hfStuckMs = s_btoHfTick ? now - s_btoHfTick : 0;
    in.restarted = s_btoRestarted;
    in.keyLost = s_obdKeyLost;
    if (!s_btoListTick && in.owner == BTO_OBD && s_btoLastAct != BTA_NONE && !in.obdBusy && !in.hold && in.sinceAct >= 2000) {
        BtCmd(BT_CMD_LISTPAIRED);   // (once: each pairing asks it anew; not right after BT_CMD_PHONE - one slot)
        s_btoListTick = now | 1;
    }
    ObdPairedLook(bt, &in);
    in.repairs = s_btoRepairs;
    switch (BtOwnerStep(in)) {
    case BTA_PHONE_OFF:
        VLog(L"bt: Bluetooth у OBD-адаптера - телефон отключаю%s", in.phone ? L"" : L" (его ещё нет)");
        BtPhoneLetGo();
        s_btoLastAct = BTA_PHONE_OFF;
        s_btoActTick = now;
        break;
    case BTA_PHONE_CONNECT:   // the last phone (bt.last), as the shell connects it (Hf_Connect + Av_Connect)
        s_btoTries++;
        s_btoLastAct = BTA_PHONE_CONNECT;
        s_btoActTick = now;
        VLog(L"bt: подключаю последний телефон (попытка %d из %d)%s", s_btoTries, kBtoPhoneTries,
             s_cfg.btLast[0] ? L"" : L" - он не известен");
        if (s_cfg.btLast[0])
            BtCmdText(BT_CMD_CONNECT, s_cfg.btLast);
        break;
    case BTA_PHONE_GIVEUP:
        VLog(L"bt: телефон не подключился за %d попытки - жду его подключения или кнопки", kBtoPhoneTries);
        s_btoLetGo = false;
        break;
    case BTA_OBD_CONNECT:
        BtObdConnectNow();
        break;
    case BTA_PHONE_BACK:
        BtFree(in.obdAddr ? L"OBD не подключился за 3 попытки" : L"OBD-адаптер не выбран");
        s_obdGaveUp = in.obdAddr;
        break;
    case BTA_OBD_STOP:
        VLog(L"obd: Bluetooth у телефона - адаптер отключаю");
        if (!tcp)
            ObdStop();
        break;
    case BTA_BT_RESTART:
        if (BtPowerState() != BT_POW_ON)   // (switched off by the user: left so)
            break;
        BtRestartBegin(in.owner == BTO_OBD ? L"телефон завис в подключении и не отключается - адаптеру мешает"
                                           : L"телефон не подключился после OBD-адаптера");
        break;
    case BTA_OBD_PAIR:
        if (in.unpaired && s_btoRepairs)   // (the first PIN did not do)
            s_obdPin = 1 - s_obdPin;
        VLog(L"obd: %s - сопрягаю, PIN %S", in.unpaired ? L"адаптер отказал и среди сопряжённых его нет"
             : in.keyLost ? L"адаптер просит сопряжение при каждом подключении (ключ потерян)"
             : L"адаптер сопряжён, но отказал дважды - заново", kObdPins[s_obdPin]);
        s_btoRepairs++;
        s_btoLastAct = BTA_OBD_PAIR;
        s_btoActTick = now;
        ObdPairNow();
        break;
    }
}

// The Wi-Fi adapter (obdtcp.h): on - Bluetooth free for the phone (one adapter at a time), the
// adapter connected while the unit is in its network (ObdWifiTick); off - its link closed
static void ObdWifiApply(bool on)   // (its switch alone: BtOwnerSet's part)
{
    s_cfg.obdWifi = on;
    ObdWifiAnew();
    SaveCfg();
    VLog(L"obd: адаптер Wi-Fi %s (%s)", on ? L"включён" : L"выключен", s_cfg.obdWifiAddr);
}

static void ObdWifiSet(bool on)
{
    ObdWifiApply(on);
    if (BtUseSettle(BU_OBDWIFI, s_cfg.netMode, s_cfg.btOwner, on) & BUA_PHONE)
        BtFree(L"OBD-адаптер по Wi-Fi");
}

static void ObdWifiAnswered(const char* a)   // connected: its address the first one from now on
{
    wchar_t w[24];
    MultiByteToWideChar(CP_ACP, 0, a, -1, w, 24);
    s_obdWifiCand = 0;
    s_obdWifiFailed = false;
    if (!a[0] || !wcscmp(w, s_cfg.obdWifiAddr))
        return;
    wcscpy(s_cfg.obdWifiAddr, w);
    SaveCfg();
    VLog(L"obd: адрес адаптера Wi-Fi - %s", w);
}

static void ObdWifiTick()   // once a second: its step (obdtcp.h ObdWifiStep), the usual addresses one after another
{
    static char s_tried[24];
    char set[24], c[kObdTcpCands][24];
    WideCharToMultiByte(CP_ACP, 0, s_cfg.obdWifiAddr, -1, set, 24, NULL, NULL);
    set[23] = 0;
    WifiInfo w;
    WifiGet(&w);
    int n = w.state == WIFI_CONNECTED ? ObdTcpCands(w.ip, set, c) : 0;
    unsigned long ip;
    int port;
    s_obdWifiIn = n > 0 && (ObdNetOurs(w.ssid) || (ObdTcpAddr(set, &ip, &port) && ObdTcpSameNet(w.ip, ip)));
    if (!s_obdWifiIn)
        ObdWifiAnew();
    ObdInfo o;
    ObdGet(&o);
    DWORD now = GetTickCount();
    ObdWifiIn in;
    in.on = s_cfg.obdWifi;
    in.netUp = s_obdWifiIn;
    in.tcp = ObdOverTcp();
    in.busy = (o.state == OBD_CONNECTING || o.state == OBD_ON) && !ObdStopping();
    in.gone = ObdGone();
    if (in.on && in.tcp && o.state == OBD_ON)
        ObdWifiAnswered(s_tried);
    else if (s_obdWifiCand >= n && s_obdWifiIn && !in.busy)
        s_obdWifiFailed = true;
    in.sinceTry = s_obdWifiTry && s_obdWifiCand >= n ? now - s_obdWifiTry : 0x7FFFFFFF;   // (a round without waits)
    switch (ObdWifiStep(in)) {
    case OWA_CONNECT:
        s_obdWifiTry = now | 1;
        strcpy(s_tried, c[s_obdWifiCand++ % n]);
        VLog(L"obd: адаптер Wi-Fi %S - подключаю (ГУ %S в сети «%s»)", s_tried, w.ip, w.ssid);
        ObdConnect(s_tried);
        break;
    case OWA_STOP:
        VLog(L"obd: %s - адаптер отключаю", !in.tcp ? L"выбран адаптер Wi-Fi, Bluetooth-адаптер"
                                            : !in.on ? L"адаптер Wi-Fi выключен" : L"ГУ вышло из сети адаптера Wi-Fi");
        ObdStop();
        break;
    }
}

// Once a second from the start: 10 s on (the MCU's link up) the source comes back. Bluetooth: the stack itself
// connects the last phone at power-on when the shell allows it; not connected after 15 s (and again at 45 s) we
// connect the one remembered (bt.last) as the shell does (Hf_Connect + Av_Connect, the proxy's BT_CMD_CONNECT),
// the phone only (no music link) - its music link (Av_Connect); then its music becomes the source (BtMusicOn) and
// plays (Av_Mute(0) + Av_Play, as the shell's play). Given up after 2 min.
// The phone's music chosen and its link gone (HU sheet 30: BT music no more until a reboot): asked again, as at the
// start - its music link when the phone is there, else the phone remembered (bt.last)
static bool PbAutoOn()
{
    return s_cfg.pbAuto != 0;
}

static void BtMusicLink()
{
    BtState bt;
    if (!BtGet(&bt, NULL) || bt.av != 0 || s_cfg.btOwner == BTO_OBD)
        return;
    if (bt.hf >= 1) {
        VLog(L"Bluetooth: музыка телефона не подключена - подключаю (A2DP)");
        BtCmd(BT_CMD_AVCONNECT);
    } else if (s_cfg.btLast[0]) {
        VLog(L"Bluetooth: телефон не подключён - подключаю %s", s_cfg.btLast);
        BtCmdText(BT_CMD_CONNECT, s_cfg.btLast);
    }
}

// 60 s on (the log is on the card by then): the MCU's source and the programs running - who plays (HU sheet 30: after a
// reboot SD music sounded with the phone's, no player of ours had started)
static void StartReport(DWORD el)
{
    static bool s_done;
    if (s_done || el < 60000)
        return;
    s_done = true;
    static TaskInfo t;
    TaskSample(&t, s_wnd);
    wchar_t s[400] = L"";
    for (int i = 0; i < t.procCount && wcslen(s) < 340; i++)
        if (!TaskIsSystem(t.proc[i].name)) {
            wcscat(s, L" ");
            wcsncat(s, t.proc[i].name, 39);
        }
    int vol, mute, src;
    VolGet(&vol, &mute, &src);
    VLog(L"запуск: через 60 с источник MCU %d, наш плеер %s; программы:%s", src, PlayerPlaying() ? L"играет" : L"нет",
         s[0] ? s : L" —");
}

static void ResumeSourceTick()
{
    DWORD el = GetTickCount() - s_bootTick;
    StartReport(el);
    if (s_resumed || el < 10000)
        return;
    int vol, mute, src;
    VolGet(&vol, &mute, &src);
    s_resuming = true;   // (ResumeByUser: not the user's)
    if (!wcscmp(s_cfg.uiSource, L"radio")) {
        VLog(L"запуск: радио (источник MCU %d)", src);
        RadioOn();
    } else if (!wcscmp(s_cfg.uiSource, L"net")) {   // the station last played (radio.station)
        NetLoadList();
        VLog(L"запуск: интернет-радио «%s»", s_cfg.radioStation);
        if (NetCur())
            NetPlayNow();
    } else if (!wcscmp(s_cfg.uiSource, L"aux")) {   // (its number learned: AuxOn)
        VLog(L"запуск: AUX (источник MCU %d)", src);
        AuxOn();
    } else if (!wcscmp(s_cfg.uiSource, L"music")) {
        VLog(L"запуск: музыка «%s»", s_cfg.musicFile);
        if (!s_chan && s_cfg.musicDir[0])
            PlayerLoadDir(s_cfg.musicDir, s_cfg.musicFile, s_cfg.musicTree, false, s_cfg.musicPos);
    } else if (!wcscmp(s_cfg.uiSource, L"bt")) {
        static DWORD s_srcAsked;
        static int s_tries;
        BtState bt;
        bool proxy = BtGet(&bt, NULL);
        bool phone = proxy && bt.av >= 1;   // A2DP connected
        if (s_cfg.btOwner == BTO_OBD) {
            VLog(L"запуск: Bluetooth у OBD-адаптера - телефон не подключаю");
        } else if (!phone) {
            if (proxy && ((s_tries == 0 && el >= 15000) || (s_tries == 1 && el >= 45000))) {
                s_tries++;
                if (bt.hf >= 1) {   // the phone is there, its music not
                    VLog(L"запуск: Bluetooth - телефон есть, подключаю музыку (A2DP)");
                    BtCmd(BT_CMD_AVCONNECT);
                } else if (s_cfg.btLast[0]) {
                    VLog(L"запуск: Bluetooth - подключаю телефон %s", s_cfg.btLast);
                    BtCmdText(BT_CMD_CONNECT, s_cfg.btLast);
                } else {
                    VLog(L"запуск: Bluetooth - последний телефон не известен, жду подключения");
                }
            }
            if (el < 120000) {
                s_resuming = false;
                return;
            }
            VLog(L"запуск: Bluetooth - телефон не подключился за 2 мин");
        } else if (src != 9 && !s_srcAsked) {
            VLog(L"запуск: Bluetooth - телефон подключён, источник BT");
            BtMusicOn();
            s_srcAsked = GetTickCount();
            s_resuming = false;
            return;
        } else if (src != 9 && GetTickCount() - s_srcAsked < 4000) {
            s_resuming = false;
            return;   // the source still switching
        } else {
            VLog(L"запуск: Bluetooth - играть (источник MCU %d, телефон %d/%d)", src, bt.av, bt.playing);
            BtCmd(BT_CMD_PLAYON);
            BtKickArm(&s_btKick, BTK_START, GetTickCount());   // (and shaken once the stream is live: field log VL6)
        }
    }
    s_resuming = false;
    s_resumed = true;
}

// Once a second: the screen and the source to remember (after the start's resume, not before it), and the phone
// connected (bt.last).
static void UiRememberTick()
{
    BtState bt;
    if (BtGet(&bt, NULL) && bt.hf >= 1 && bt.devAddr[0]) {
        wchar_t a[18];
        BtText(bt.devAddr, a, 18);
        if (wcscmp(a, s_cfg.btLast)) {
            wcscpy(s_cfg.btLast, a);
            VLog(L"запомнить: телефон %s", a);
            CfgSoon();
        }
    }
    if (!s_resumed)
        return;
    PlayerPosTick();   // the music's and the video's places in their files (music.pos, video.pos)
    VidPosTick();
    const wchar_t* sc = UiScreenKey();
    const wchar_t* so = UiSourceKey();
    const wchar_t* sm = NULL;
    for (int i = 0; i < (int)(sizeof(kUiScreens) / sizeof(kUiScreens[0])); i++)
        if (kUiScreens[i].s == s_media)
            sm = kUiScreens[i].key;
    if (sm && wcscmp(sm, s_cfg.uiMedia)) {
        wcscpy(s_cfg.uiMedia, sm);
        CfgSoon();
    }
    if ((sc && wcscmp(sc, s_cfg.uiScreen)) || (so && wcscmp(so, s_cfg.uiSource))) {
        if (sc)
            wcscpy(s_cfg.uiScreen, sc);
        if (so)
            wcscpy(s_cfg.uiSource, so);
        VLog(L"запомнить: экран «%s», источник «%s»", s_cfg.uiScreen, s_cfg.uiSource);
        CfgSoon();
    }
}

static void Nav(Screen s)
{
    s_outWnd = NULL;
    if (s == S_RADIO)
        RadioOn();
    s_histLen = 0;
    s_status[0] = 0;
    s_editMode = false;
    s_screen = s;
    s_screenTick = GetTickCount();
    if (Section(s) == 2)
        s_media = s;
}

// A swipe turns the page of a paged screen (kPagers: some go round, the others stop - false at the first / last
// page) or the photo viewer's picture.
static bool Swipe(int dir)
{
    if (s_screen == S_PHOTO_VIEW) {
        PhotoStep(dir);
        return true;
    }
    const Pager* p = PagerOf(s_screen);
    int to;
    if (!p || !PageStep(*p, dir, &to))
        return false;
    if (s_screen == S_RADIO)
        RadioPageTo(to);   // (its band too)
    else
        *p->page = to;
    return true;
}

// Day / night, two things set apart: the theme - VestaHome's colours a third darker, OSMapsCE's night map (VestaCore
// vnight) - and the unit's backlight (the shell's key: the MCU switches it and reports 0x4105, its own brightness
// for each).
static void SetTheme(bool night)
{
    if (night != s_night)   // (sheet 41: Android Auto fell after the theme was changed by hand - when, in the log)
        VLog(L"тема: %s", night ? L"ночь" : L"день");
    s_night = night;
    NightShare(night);
}

static void SetLight(bool night)
{
    if (s_mcuNight != (night ? 1 : 0))
        McuKey(night ? 0x65 : 0x64, false);
    s_mcuNight = night ? 1 : 0;   // at once in the settings; the MCU's 0x4105 confirms
}

static DWORD s_lastTouch;   // the last tap: the screen saver counts from it

// Sunrise or sunset for the day of the year, minutes after local midnight; -1: the sun stays down, -2: up.
// The almanac's algorithm (zenith 90.833 deg), good to a couple of minutes.
static int SunEvent(int doy, double lat, double lon, bool rise)
{
    const double k = 3.14159265358979 / 180;
    double lh = lon / 15, t = doy + ((rise ? 6 : 18) - lh) / 24;
    double m = 0.9856 * t - 3.289;
    double l = fmod(m + 1.916 * sin(m * k) + 0.020 * sin(2 * m * k) + 282.634 + 720, 360);
    double ra = fmod(atan(0.91764 * tan(l * k)) / k + 720, 360);
    ra = (ra + floor(l / 90) * 90 - floor(ra / 90) * 90) / 15;
    double sd = 0.39782 * sin(l * k), cd = cos(asin(sd));
    double ch = (cos(90.833 * k) - sd * sin(lat * k)) / (cd * cos(lat * k));
    if (ch > 1)
        return -1;
    if (ch < -1)
        return -2;
    double h = (rise ? 360 - acos(ch) / k : acos(ch) / k) / 15;
    double ut = h + ra - 0.06571 * t - 6.622 - lh;
    return ((int)floor(ut * 60 + 0.5) + s_cfg.tzMin + 2880) % 1440;
}

// The automatic mode's answer for now: night between sunset and sunrise (the place: the GPS's last fix, else home,
// else 7:00-20:00). rise / set for the settings' line.
static bool SunNight(int* rise, int* set)
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    static const int kDays0[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    int doy = kDays0[(t.wMonth + 11) % 12] + t.wDay + (t.wMonth > 2 && t.wYear % 4 == 0 ? 1 : 0);
    int now = t.wHour * 60 + t.wMinute;
    double lat, lon;
    int a = 7 * 60, b = 20 * 60;
    if (HerePlace(0xFFFFFFFF, &lat, &lon) != PLACE_NONE) {   // (the fix, else the last place, else home)
        a = SunEvent(doy, lat, lon, true);
        b = SunEvent(doy, lat, lon, false);
    }
    *rise = a;
    *set = b;
    if (a == -1 || b == -1)
        return true;    // polar night
    if (a == -2 || b == -2)
        return false;   // polar day
    return a < b ? now < a || now >= b : now >= b && now < a;
}

// Applies the theme's and the backlight's modes. "By the sun" switches when the sun's answer changes (a switch by
// hand - the bar, the shell, OSMapsCE - holds until the next sunrise / sunset); force: apply all now (the start,
// a choice in the settings).
// The lights' answer (lightnight.h: "Авто по габаритам / ближнему", the CAN module's state; -1 none - the sun's)
static int NightByLights()
{
    VCan3 c;
    DWORD age;
    bool fresh = s_cfg.nightBy != NB_SUN && VCan3ShmGet(&c, &age) && age < kVCan3FreshMs;
    return LightNight(s_cfg.nightBy, fresh, fresh && c.hasLight, fresh ? c.light : 0);
}

static void NightAuto(bool force)
{
    static int s_last = -1;
    int a, b;
    int n = SunNight(&a, &b) ? 1 : 0, l = NightByLights();
    if (l >= 0)
        n = l;
    bool edge = n != s_last || force;
    if (n != s_last)
        VLog(L"экран: по %s %s", l >= 0 ? L"фарам" : L"солнцу", n ? L"ночь" : L"день");
    s_last = n;
    if (s_cfg.themeMode == 0 ? edge : force)
        SetTheme(s_cfg.themeMode == 0 ? n != 0 : s_cfg.themeMode == 2);
    if (s_cfg.lightMode == 0 ? edge : force)
        SetLight(s_cfg.lightMode == 0 ? n != 0 : s_cfg.lightMode == 2);
}

// Settings -> Screen: the theme's and the backlight's day / night, the bar's side, the screen saver (its own page), the
// touch calibration, the theme. (No brightness: the display takes only the day and the night levels - HU 2026-10-20,
// the user.)
static void ScrSetScreen(HDC dc)
{
    static const wchar_t* bar[2] = { L"Внизу", L"Слева" };
    static const wchar_t* by[kNightBys] = { L"Солнцу", L"Габаритам", L"Ближнему" };
    Settings(dc, S_SET_SCREEN);
    wchar_t sub[48];
    int a, b;
    SunNight(&a, &b);
    if (a >= 0 && b >= 0)   // "auto": the sun's times
        _snwprintf(sub, 48, L"восход %d:%02d · закат %d:%02d", a / 60, a % 60, b / 60, b % 60);
    else
        wcscpy(sub, a == -1 ? L"полярная ночь" : L"полярный день");
    int light = s_mcuNight;
    // (7 rows, scrolled: "Авто по" - the user 2026-12-14, the CAN panel's NightMode)
    int y = SetScrollBegin(dc, 7) - kSetHS, d = 6 + kSetPad;
    for (int row = 0; row < 2; row++) {   // the theme, the backlight: АВТО / ДЕНЬ / НОЧЬ
        int mode = row ? s_cfg.lightMode : s_cfg.themeMode;
        Action act = row ? A_LIGHT : A_THEME;
        SetRowS(dc, y += kSetHS, row ? L"Подсветка" : L"День и ночь",
                row ? (light < 0 ? L"нет данных от MCU" : light ? L"сейчас ночная" : L"сейчас дневная") : sub);
        Button(dc, 408, y + d, 96, 44, L"Авто", mode == 0 ? B_SEL : B_N, IC_NONE, 15, 0, act, 0);
        Button(dc, 512, y + d, 96, 44, L"День", mode == 1 ? B_SEL : B_N, IC_SUN, 15, 22, act, 1);
        Button(dc, 616, y + d, 96, 44, L"Ночь", mode == 2 ? B_SEL : B_N, IC_MOON, 15, 22, act, 2);
    }
    int l = NightByLights();
    SetRowS(dc, y += kSetHS, L"Авто по", s_cfg.nightBy == NB_SUN ? L"восходу и закату" : l < 0 ?
            L"нет данных CAN о фарах — по солнцу" : l ? L"фары включены — ночь" : L"фары выключены — день");
    s_seg[G_NIGHTBY] = s_cfg.nightBy;
    Seg(dc, 408, y + d, 304, 44, by, kNightBys, G_NIGHTBY, 15);
    // (the user 2026-12-11: in 2.0 "Слева" is the main screen's and the widgets' placing only; the settings keep theirs)
    SetRowS(dc, y += kSetHS, L"Панель", L"главная и расстановка виджетов");
    s_seg[G_BAR] = s_cfg.barLeft ? 1 : 0;
    Seg(dc, 408, y + d, 304, 44, bar, 2, G_BAR, 15);
    wchar_t sv[64];
    if (s_cfg.saverMin > 0)
        _snwprintf(sv, 64, L"через %d мин · часы %s", s_cfg.saverMin, SaverPlaceName(s_cfg.saverPlace));
    else
        wcscpy(sv, L"выключена");
    sv[63] = 0;
    SetRowS(dc, y += kSetHS, L"Заставка", sv, false, A_SCREEN, S_SET_SAVER);
    Chevron(dc, 680, y + 12 + kSetPad);
    SetRowS(dc, y += kSetHS, L"Калибровка экрана", L"системные перекрестья", false, A_CALIBRATE);
    Chevron(dc, 680, y + 12 + kSetPad);
    wchar_t acc[128];   // the theme, the accent and the saver's background (moved here from "General" 2026-10-26)
    _snwprintf(acc, 128, L"%s · акцент: %s", ThemeTitle(s_cfg.theme), AccentName());
    acc[127] = 0;
    SetRowS(dc, y += kSetHS, L"Тема", acc, true, A_SCREEN, S_SET_THEME);
    Disc(dc, 644, y + 28 + kSetPad, 9, kOrange);
    Chevron(dc, 680, y + 12 + kSetPad);
    SetScrollEnd(dc);
}
