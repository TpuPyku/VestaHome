// vh_sources.inc - part of home.cpp (included there, in order): one sound source at a time, the beep, the keypad tones.

// ---- one source at a time (HU 2026-10-20: the radio stayed on under our music, Bluetooth played with it). The
// radio and Bluetooth music are the MCU's own sources; ours (music, internet radio, video) sound through waveOut
// only while the MCU's source is "media" (0x4904 06/07) - turned on as the shell's "USB music" does it:
// SendMediaSourceSelect(5, 3) after its 0x30.
// ---- the MCU's main menu keys (0x7F radio, 0x84 BT): taken only in its main menu (0x1102 00 16) - the shell goes
// there by "back" 0x30, a level a press (2 from the SD player or Bluetooth's music; Ghidra + the shell's logs
// 2026-10-29: our 0x7F from the player was ignored - the radio silent, its presets dead). After each "back" up to
// 0.5 s for the MCU's answer: the main menu - the key; a level below (0x9101 / 0x8902 / 0x8905) - back again; no
// answer - it is there already (it answers none in the main menu). At most 4 backs.
enum { TIMER_MENUKEY = 24, kMenuBacks = 4 };
static int   s_mkKey;     // the key waiting (0: none)
static int   s_mkBacks;
static DWORD s_mkSent;    // the last back (0: none yet)

static void MenuKeyNow()
{
    KillTimer(s_wnd, TIMER_MENUKEY);
    int key = s_mkKey;
    s_mkKey = 0;
    DWORD now = GetTickCount();
    VLog(L"mcu: клавиша 0x%02X после «назад» x%d (%s)", key, s_mkBacks,
         s_menuMain ? L"главное меню" : s_mkBacks >= kMenuBacks ? L"меню не подтверждено" : L"без ответа - уже там");
    McuKey(key, false);
    s_menuMain = false;   // (the key leaves the main menu - the radio's or the phone's; the MCU says nothing of it: HU
                          // 2026-10-31, radio -> Bluetooth: 0x84 sent with no "back" from the radio's menu, ignored)
    if (key == 0x7F) {
        SrcAsked(SrcBit(0));
        s_radioSrcAsk = now;   // (the preset 1.5 s after the key itself)
    } else if (key == 0x84)
        SetTimer(s_wnd, TIMER_BTSRC, 800, NULL);   // then Bluetooth's music key 0x54
}

static void MenuKeyStep()   // TIMER_MENUKEY, every 100 ms
{
    if (!s_mkKey)
        return;
    DWORD now = GetTickCount();
    bool answered = s_mkSent && (LONG)(s_menuTick - s_mkSent) >= 0;
    if ((!s_mkSent && s_menuMain) || (answered && (s_menuMain || s_mkBacks >= kMenuBacks)) ||
        (s_mkSent && !answered && now - s_mkSent >= 500)) {
        MenuKeyNow();
        return;
    }
    if (s_mkSent && !answered)
        return;   // waiting for the answer
    McuKey(0x30, false);
    s_mkSent = GetTickCount() | 1;
    s_mkBacks++;
}

static void MainMenuKey(int key)
{
    s_mkKey = key;
    s_mkBacks = 0;
    s_mkSent = 0;
    SetTimer(s_wnd, TIMER_MENUKEY, 100, NULL);
    MenuKeyStep();
}

// Our "media" asked (SendMediaSourceSelect(5, 3)): VestaStub answers the MCU's player request (0x9101) with the card
// only then - its answer to every 0x9101 put the MCU back into the player after each "back" (2026-10-29)
static void MediaAskSignal(bool on)
{
    static HANDLE s_ev;
    if (!s_ev)
        s_ev = CreateEvent(NULL, TRUE, FALSE, L"VestaMediaAsk");
    if (s_ev)
        on ? SetEvent(s_ev) : ResetEvent(s_ev);
}

static void OursQuiet()   // the radio or Bluetooth takes over: our players stop (pause)
{
    NetStop();
    if (PlayerPlaying()) {
        s_bass.pause(s_chan);
        s_musicHeld = true;   // "Music" opened again: it goes on (MusicBackOnTab)
    }
    VidPauseForAudio();
}

// Our sound under a call (callwin.h CallHoldStep; VL11 2026-12-12: the flash's music played on through the ring at
// the phone's volume - loud): paused as it starts, back on as it ends (the radio chosen meanwhile - left so).
static void CallSoundHold(bool started, bool over)
{
    static int s_held;
    int playing = (PlayerPlaying() ? CH_MUSIC : 0) | (s_netOn ? CH_NET : 0) | (s_vidState == VID_PLAYING ? CH_VIDEO : 0);
    CallHold h = CallHoldStep(s_held, started, over, playing);
    s_held = h.held;
    if (h.pause) {
        if (h.pause & CH_NET)
            NetStop();
        if (h.pause & CH_MUSIC)
            s_bass.pause(s_chan);
        VidPauseForAudio();
        VLog(L"звонок: наш звук на паузу (%d)", h.pause);
    }
    if (!h.resume || s_src == 0)
        return;
    if ((h.resume & CH_MUSIC) && s_chan)
        s_bass.play(s_chan, FALSE);
    if (h.resume & CH_NET)
        NetPlayNow();
    if ((h.resume & CH_VIDEO) && s_vidState == VID_PAUSED) {
        VideoPause(false);
        s_vidState = VID_PLAYING;
    }
    VLog(L"звонок окончен: наш звук дальше (%d)", h.resume);
}

static void BtQuiet()   // the phone's music paused (inaudible under another source, it would still stream)
{
    BtState bt;
    if (BtGet(&bt, NULL) && bt.av == 2)
        BtCmd(BT_CMD_PAUSE);
}

// The screen after a source changed not by us - MODE, the phone (the user 2026-10-29): with VestaHome in front on the
// radio, the music or the Bluetooth music only (the home screen's widget shows it; another program in front, the
// settings, the phone - untouched): the media -> "Music", Bluetooth -> its tab, the radio -> the radio (its preset's page).
// The same change opens the volume window first (a screen over the one left: HU 2026-10-29 - the screen stayed), so
// then the screen under it follows, the window closing onto the new one.
static void BuildButtons();

// The removable volumes our music (loaded) and video (playing) are on (VolumeBit; for CardOutRadio).
static int PlayingVolumes()
{
    int v = s_chan ? VolumeBit(s_plDir) : 0;
    if (s_vidState == VID_PLAYING || s_vidState == VID_PAUSED)
        v |= VolumeBit(s_vpDir);
    return v;
}

static void FollowSource(int src)
{
    if (!IsWindowVisible(s_wnd) || GetForegroundWindow() != s_wnd)
        return;
    bool over = s_screen == S_VOLUME && s_histLen > 0;
    Screen* at = over ? &s_hist[s_histLen - 1] : &s_screen;
    if (*at != S_RADIO && *at != S_AUDIO && *at != S_AUDIO_LIST && *at != S_AUDIO_BT && *at != S_AUX)
        return;   // (the music's list too: it stayed through MODE's round - the user 2026-11-27)
    Screen to = src == 6 || src == 7 ? S_AUDIO : src == 9 ? S_AUDIO_BT : src == 0 ? S_RADIO
              : src == s_auxSrc ? S_AUX : *at;
    if (to == *at)
        return;
    VLog(L"источник %d: экран следом%s", src, over ? L" (под окном громкости)" : L"");
    if (over) {
        *at = to;
        s_media = to;   // (as Go does for the media screens)
    } else {
        Go(to, false);
    }
    BuildButtons();
    Redraw();
}

// The phone's play started by itself while another source sounds: paused at once, as the stock shell does (the user
// 2026-11-11: no switching to Bluetooth by the phone - an SMS notification took the radio, sheet 29 p. 34; was the
// source to Bluetooth since 2026-10-29). Once per play started while we watch (the playing state's edge), after it has
// played 3 s on (a notification's sound left alone: HU sheet 30).
static void PhonePlayTakes(int src, DWORD now)
{
    static int s_avWas = -1;
    static DWORD s_playFrom;   // the play's start seen; 0: none to watch (not playing, paused already, or before us)
    BtState bt;
    if (!BtGet(&bt, NULL))
        return;
    if (bt.av != s_avWas)   // (HU 2026-10-29: it worked twice, then not - whether the phone's state came at all)
        VLog(L"телефон: музыка %d -> %d (источник %d, наше переключение %lu с назад)", s_avWas, bt.av, src,
             (now - s_srcByUs) / 1000);
    if (bt.av == 2 && s_avWas >= 0 && s_avWas != 2)
        s_playFrom = now ? now : 1;
    if (bt.av != 2)
        s_playFrom = 0;
    if (s_playFrom && PhonePaused(src, now - s_srcByUs, now - s_playFrom, McuHostOn())) {
        VLog(L"телефон: играет сам при источнике %d - пауза", src);
        BtCmd(BT_CMD_PAUSE);
        s_playFrom = 0;
    }
    s_avWas = bt.av;
}

// The phone's music "plays, but no sound" (the user 2026-11-15: BT on, the track goes on, nothing heard; the stack's
// A2DP state normal, the MCU on Bluetooth): every 10 s while Bluetooth is the source or the phone plays - the MCU's
// source, volume and mute, the phone's state and whether its track moves, the call audio, each sound device's volume.
// The moment it goes silent is then in the log next to what changed.
static void BtSoundWatch(int src, DWORD now)
{
    static DWORD s_last;
    static int s_posWas = -1;
    if (now - s_last < 10000)
        return;
    BtState bt;
    if (!BtGet(&bt, NULL) || (src != 9 && bt.av != 2))
        return;
    s_last = now;
    int vol, mute, s;
    VolGet(&vol, &mute, &s);
    wchar_t dev[120] = L"";
    int o = 0;
    for (UINT i = 0, n = waveOutGetNumDevs(); i < n && i < 8 && o < 100; i++) {
        DWORD v = 0;
        MMRESULT r = waveOutGetVolume((HWAVEOUT)(UINT_PTR)i, &v);
        o += _snwprintf(dev + o, 120 - o, r == MMSYSERR_NOERROR ? L" %u:%04X" : L" %u:-", i, (unsigned)(v & 0xFFFF));
    }
    VLog(L"BT-звук: источник %d, громкость %d%s, телефон %d/%d, трек %d с%s, звонок %d; устройства%s", src, vol,
         mute ? L" (MUTE)" : L"", bt.av, bt.playing, bt.posMs / 1000,
         s_posWas < 0 ? L"" : bt.posMs != s_posWas ? L" (идёт)" : L" (стоит)", bt.hfAudio, dev);
    s_posWas = bt.posMs;
}

// The phone's music sink shaken once its stream is live (btkick.h; field log VL6 2026-12-02: after a start in reverse
// the track ran, the MCU on Bluetooth, no sound till a reboot): after the start's play and after each reverse.
static BtKick s_btKick;

void BtKickReverseEnded()   // (camwin.cpp)
{
    BtKickArm(&s_btKick, BTK_REVERSE, GetTickCount());
}

static void BtKickTick(int src, DWORD now)
{
    BtState bt;
    wchar_t line[160];
    bool kick = BtKickStep(&s_btKick, now, BtGet(&bt, NULL), &bt, src, line, 160);
    if (line[0])
        VLog(L"%s", line);
    if (kick)
        BtCmd(BT_CMD_AUDIOKICK);
}

static void MediaSource()   // one of our players starts
{
    BtQuiet();
    int vol, mute, src;
    VolGet(&vol, &mute, &src);
    // media: ours sound; Bluetooth's path too, but under our host the media asked for all the same (the user
    // 2026-11-08: BT -> SD music, the phone's went on for seconds over ours - the pause reaches it late; the media
    // source takes the channel from Bluetooth at once)
    if (src == 6 || src == 7 || (src == 9 && !McuHostOn()))
        return;
    DWORD now = GetTickCount();
    if ((src == 0 || src == 9) && SrcJustTurned(src, s_srcNow, SrcOurs(now, s_srcByUs, s_srcWant, src), now - s_srcTurnTick)) {
        VLog(L"источник: %d только что выбран (MODE) - медиа не забираю, наш плеер на паузу", src);
        OursQuiet();
        return;
    }
    if (McuHostOn()) {   // no shell: its main menu's "Media" (FUN_005f7cdc, Ghidra 2026-10-27) - the MCU knows the
        VLog(L"источник: медиа для нашего звука (было %d)", src);   // cards from our host now, MODE turns it 07
        MediaAskSignal(true);
        McuSend2("SPApi_SendMediaSourceSelect", 5, 3);
        SrcAsked(SrcBit(6) | SrcBit(7));
        s_mediaAsk = s_srcByUs;
        return;
    }
    // Straight to Bluetooth's path: SendMediaSourceSelect never made it "media" by itself, and it woke the shell's
    // media player - with it our video stayed black, sound only (HU 2026-10-20-3; the picture was there on the
    // 18th, before the call): the hardware overlay is one.
    VLog(L"источник: путь Bluetooth для нашего звука (было %d)", src);
    MainMenuKey(0x84);
    SrcAsked(SrcBit(9));
    s_btPathTick = s_srcByUs;
}


static void VidStep(int dir)
{
    if (s_vpCount > 0)
        VidPlay((s_vpCur + dir + s_vpCount) % s_vpCount);
}

// A seek, logged with where the video is a second later (VidTick): a tap in the bar's middle now and then took it to
// the very end (the user 2026-11-28) - the log tells whether the length was wrong or the stream went there itself
static DWORD s_vidSeekTick;
static double s_vidSeekAim;

static void VidSeekGo(double to, double pos, double len)
{
    if (to < 0)
        return;
    VLog(L"видео: перемотка %d -> %d с из %d", (int)pos, (int)to, (int)len);
    VideoSeek(to);
    s_vidSeekAim = to;
    s_vidSeekTick = GetTickCount() | 1;
}

static void VidWheel(int dir)   // the wheel's up / down: the next / previous video, or 10 s (Настройки -> Медиа)
{
    double pos, len;
    if (!s_cfg.videoWheelSeek)
        VidStep(dir);
    else if (VideoTimes(&pos, &len))   // (pressed again before the last seek is through: from where it goes)
        VidSeekGo(VidSeekStep(len, s_vidSeekTick ? s_vidSeekAim : pos, dir * VID_WHEEL_S), pos, len);
}

static void VidSeekAt(int x)   // the finger's x on the bar
{
    double pos, len;
    if (VideoTimes(&pos, &len))
        VidSeekGo(VidSeekBar(len, VidBarK(x, kVidBarX, kVidBarW), kVidBarW), pos, len);
}

static void VidBarDrag(int x)   // the finger on the bar: the knob and the time follow it
{
    s_vidBarX = x;
    RedrawArea(0, kVidBarTop, 800, 480);
}

static void VidBarUp(int x)   // let go: the seek there
{
    s_vidBarX = -1;
    VidSeekAt(x);
}

static int CarKmh()
{
    Gps g;
    GpsGet(&g);
    if (g.carTick && GetTickCount() - g.carTick < 3000)
        return g.carSpeed;
    return GpsFresh(g, 5000) ? (int)g.speedKmh : 0;
}

// Every 250 ms while a video is open: its bus, the end (the next file of the folder), the car's speed; the
// player's bar once a second.
static void VidTick()
{
    if (s_vidState == VID_NONE || s_vidState == VID_ERROR) {
        KillTimer(s_wnd, TIMER_VIDEO);
        return;
    }
    int was = s_vidState;
    if (!s_vidParked)   // parked: no pipeline, only the speed is watched (to come back when the car stops)
        s_vidState = VideoPoll(s_vidMsg, 160);
    if (s_vidSeekTo > 0 && s_vidState == VID_PLAYING) {   // back from parking: the position once it can seek
        double pos, len;
        if (VideoTimes(&pos, &len) && len > 0) {
            VideoSeek(s_vidSeekTo);
            s_vidSeekTo = 0;
        }
    }
    if (s_vidSeekTick && GetTickCount() - s_vidSeekTick >= 1500) {
        s_vidSeekTick = 0;
        double pos, len;
        VideoTimes(&pos, &len);
        VLog(L"видео: после перемотки на %d с - %d с из %d%s", (int)s_vidSeekAim, (int)pos, (int)len,
             s_vidState == VID_ENDED ? L", конец файла" : L"");
    }
    if (s_vidState == VID_ENDED && was != VID_ENDED && s_vpCur + 1 < s_vpCount) {
        VidPlay(s_vpCur + 1);
        return;
    }
    int kmh = CarKmh();
    bool moving = !s_cfg.videoMoving && (s_vidMoving ? kmh >= 3 : kmh >= 8);   // a margin against flicker
    bool redraw = moving != s_vidMoving || s_vidState != was;
    s_vidMoving = moving;
    static DWORD s_barTick;
    bool bar = false;
    if (s_screen == S_VIDEO_PLAY && GetTickCount() - s_barTick >= 1000) {
        s_barTick = GetTickCount();
        bar = true;
    }
    if (VhSeen()) {
        if (redraw)
            Redraw();
        else if (bar && !s_vidFull)
            RedrawArea(0, 398, 800, 480);   // the bar and the times
    }
}

static int VidPages()
{
    int per = kVidRows * kVidCols;
    return s_vidCount ? (s_vidCount + per - 1) / per : 1;
}

// Media -> video (design 0.6): the path line ("‹" up, a tap on the path - the volumes), then the volumes, folders
// and videos; a file plays its folder from it. Pages: a swipe, the dots.
static void ScrVideo(HDC dc)
{
    if (!s_vidRead)
        VidOpenDir(s_cfg.videoDir[0] && GetFileAttributes(s_cfg.videoDir) != 0xFFFFFFFF ? s_cfg.videoDir : L"");
    Frame(dc, L"Медиа · Видео");
    MediaTabs(dc, S_VIDEO, IC_NONE, A_NONE, 0);
    if (s_vidPage >= VidPages())
        s_vidPage = VidPages() - 1;
    DirPath(dc, s_vidDir, A_VUP, 0, 1, VidPages() > 1 ? 608 : 784);
    DirEntries(dc, s_vidDir, s_vids, s_vidCount, s_vidPage, kVidRows, kVidCols, A_VFILE, IC_VIDEO,
               s_vpCur >= 0 && !_wcsicmp(s_vpDir, s_vidDir) ? s_vp[s_vpCur] : NULL, L"Здесь нет папок и видео");
    ListPages(dc, s_vidPage, VidPages(), 112, 40);   // (a main screen: the bottom bar below - its arrows on the path line)
}

// The player: the picture (our child window) between the top bar and the dock: the bar (a tap seeks), the
// list, previous, play / pause, next, the whole screen, the settings.
static void ScrVideoPlay(HDC dc)
{
    const wchar_t* name = s_vpCur >= 0 ? s_vp[s_vpCur] : NULL;
    wchar_t s[MAX_PATH + 16];
    _snwprintf(s, MAX_PATH + 16, L"Видео · %s", name ? name : L"Нет файла");
    s[MAX_PATH + 15] = 0;
    Frame(dc, s);
    Fill(dc, 0, 56, 800, 398, RGB(0, 0, 0));
    if (s_vidState == VID_ERROR || s_vidState == VID_NONE) {
        T(dc, 400, 210, s_vidState == VID_ERROR ? L"Видео не играет" : L"Ничего не открыто", 22, kText, 700, AL_MID, 720);
        T(dc, 400, 244, s_vidState == VID_ERROR ? s_vidMsg : L"Выберите файл в «Медиа → Видео»", 16, kMuted, 400,
          AL_MID, 720);
    } else if (s_vidMoving) {
        T(dc, 400, 210, L"В движении — пауза", 22, kText, 700, AL_MID, 720);
        T(dc, 400, 244, L"Картинка вернётся на остановке (или включите её в настройках видео)", 16, kMuted, 400,
          AL_MID, 720);
    }
    Dock(dc);
    double pos = 0, len = 0;
    bool have = (s_vidState == VID_PLAYING || s_vidState == VID_PAUSED || s_vidState == VID_ENDED) &&
                VideoTimes(&pos, &len);
    bool drag = have && s_vidBarX >= 0 && len > 0;
    int k = drag ? VidBarK(s_vidBarX, kVidBarX, kVidBarW) : len > 0 ? (int)(pos * kVidBarW / len) : 0;
    if (drag)
        pos = len * k / kVidBarW;   // (the time where the finger is)
    R(dc, kVidBarX, 414, kVidBarW, 6, 3, kLine);
    if (have) {
        R(dc, kVidBarX, 414, k > 6 ? k : 6, 6, 3, kOrange);
        Disc(dc, kVidBarX + k, 417, drag ? 11 : 8, drag ? kOrange : kText);
        Zone(kVidBarX - 16, kVidBarTop, kVidBarW + 32, kVidBarBottom - kVidBarTop, A_VSEEK, 0);   // (home.cpp: the drag)
    }
    Mmss(s, 16, pos);
    T(dc, 16, 422, s, 15, kMuted, 600);
    Mmss(s, 16, len);
    T(dc, 784, 422, s, 15, kMuted, 600, AL_END);
    IconBtn(dc, IC_LIST, 124, 430, 40, kText, A_BACK);
    IconBtn(dc, IC_PREV, 236, 430, 40, kText, A_VPREV);
    bool down = Zone(376, 426, 48, 48, A_VPLAY);
    Disc(dc, 400, 450, 24, down ? kFacet : kOrange);
    Ico(dc, s_vidState == VID_PLAYING ? IC_PAUSE : IC_PLAY, 384, 434, 32, kInk);
    IconBtn(dc, IC_FWD, 524, 430, 40, kText, A_VNEXT);
    IconBtn(dc, s_vidFull ? IC_UNFULL : IC_FULL, 632, 430, 40, s_vidFull ? kOrange : kText, A_VFULL);
    // no settings button: they are in "Настройки -> Медиа" (the bottom bars - common buttons only, the user)
}
