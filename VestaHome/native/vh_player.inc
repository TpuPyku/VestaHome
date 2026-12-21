// vh_player.inc - part of home.cpp (included there, in order): the music player (BASS).

// ---- player: local music through BASS 2.4.12 (un4seen; bass.dll and its plugins for CE/ARM, from the
// SinglePlayer package - MAIN/SinglePlayer), loaded at run time from bass\ next to the exe, so the exe still
// imports COREDLL (+ WS2) only. The shell's GStreamer (GstProbe) had no AAC and no ICY; BASS plays MP3/MP2/OGG/WAV
// itself, AAC/M4A, FLAC, ALAC and MPC through plugins. The sound goes out through waveOut like any program's:
// switching the MCU's source radio <-> media is not done yet. Playlist = the audio files of the track's folder.
#define WM_APP_PLAYER (WM_APP + 21)
typedef unsigned __int64 QWORD;
typedef BOOL  (WINAPI *BassInitFn)(int, DWORD, DWORD, HWND, const void*);
typedef DWORD (WINAPI *BassPluginLoadFn)(const void*, DWORD);
typedef DWORD (WINAPI *BassStreamFileFn)(BOOL, const void*, QWORD, QWORD, DWORD);
typedef BOOL  (WINAPI *BassChanFn)(DWORD);
typedef BOOL  (WINAPI *BassPlayFn)(DWORD, BOOL);
typedef DWORD (WINAPI *BassActiveFn)(DWORD);
typedef QWORD (WINAPI *BassLenFn)(DWORD, DWORD);
typedef BOOL  (WINAPI *BassSetPosFn)(DWORD, QWORD, DWORD);
typedef double (WINAPI *BassB2SFn)(DWORD, QWORD);
typedef void  (CALLBACK *BassSyncProc)(DWORD, DWORD, DWORD, void*);
typedef DWORD (WINAPI *BassSyncFn)(DWORD, DWORD, QWORD, BassSyncProc, void*);
typedef int   (WINAPI *BassErrFn)(void);
typedef const char* (WINAPI *TagsReadFn)(DWORD, const char*);
// a "file" read by callbacks (the internet radio: BASS_StreamCreateFileUser, BASS_FILEPROCS)
typedef void  (CALLBACK *BassFileCloseProc)(void*);
typedef QWORD (CALLBACK *BassFileLenProc)(void*);
typedef DWORD (CALLBACK *BassFileReadProc)(void*, DWORD, void*);
typedef BOOL  (CALLBACK *BassFileSeekProc)(QWORD, void*);
struct BassFileProcs { BassFileCloseProc close; BassFileLenProc length; BassFileReadProc read; BassFileSeekProc seek; };
typedef DWORD (WINAPI *BassStreamUserFn)(DWORD, DWORD, const BassFileProcs*, void*);
enum { BASS_UNICODE_F = 0x80000000, BASS_SYNC_END_F = 2, BASS_SYNC_STALL_F = 6, BASS_ACTIVE_PLAYING_F = 1,
       BASS_ACTIVE_PAUSED_F = 3, BASS_STREAMFILE_BUFFER_F = 1, BASS_STREAM_BLOCK_F = 0x100000,
       kPlMax = 400, kMusRows = 4, kMusCols = 2, kMusMax = 400 };

static struct {
    int              state;   // 0 not loaded yet, 1 ready, -1 no bass.dll, -2 BASS_Init failed
    BassInitFn       init;
    BassPluginLoadFn pluginLoad;
    BassStreamFileFn streamFile;
    BassChanFn       streamFree, pause, stop;
    BassPlayFn       play;
    BassActiveFn     active;
    BassLenFn        getLength, getPos;
    BassSetPosFn     setPos;
    BassB2SFn        b2s;
    BassSyncFn       setSync;
    BassErrFn        error;
    TagsReadFn       tags;
    BassStreamUserFn streamUser;
    BassErrFn        freeAll;   // BASS_Free
    DWORD            initTick;  // BASS_Init's (the output renewed: BassRenew)
} s_bass;

// Only one of the music, the internet radio and the video plays: each one starting stops / pauses the others.
static void NetStop();
static void AddonSoundTaken();   // (vh_plugins.inc) an add-on's own music told it lost the sound
static void RedrawAreaFrom(int l, int t, int r, int b, const char* file, int line);

static DWORD    s_chan;                    // the stream playing (0 = none)
static wchar_t  s_plDir[MAX_PATH];         // the playlist's folder
static wchar_t* s_pl[kPlMax];              // its audio files (names), sorted
static int      s_plCount, s_plCur = -1;
static int      s_order[kPlMax], s_plPos;  // the playing order (shuffled or as they are) and s_plCur's place in it
static wchar_t  s_tTitle[96], s_tArtist[96], s_tAlbum[96];
// the folder browser of "Media -> list": "" = the volumes
static wchar_t  s_musDir[MAX_PATH];
static wchar_t* s_mus[kMusMax];            // entries: folders first ("\" at the end), then audio files
static int      s_musCount, s_musPage;

#ifdef UNDER_CE
#define BASS_PROC(name) GetProcAddress(lib, L##name)
#else
#define BASS_PROC(name) GetProcAddress(lib, name)
#endif

static bool BassLoad()
{
    if (s_bass.state)
        return s_bass.state > 0;
    wchar_t dir[MAX_PATH], path[MAX_PATH];
    _snwprintf(dir, MAX_PATH, L"%sbass\\", s_dir);
    _snwprintf(path, MAX_PATH, L"%sbass.dll", dir);
    HMODULE lib = LoadLibrary(path);
    if (!lib) {   // also right next to the exe
        wcscpy(dir, s_dir);
        _snwprintf(path, MAX_PATH, L"%sbass.dll", dir);
        lib = LoadLibrary(path);
    }
    if (!lib) {
        s_bass.state = -1;
        VLog(L"плеер: нет bass.dll (%sbass\\)", s_dir);
        return false;
    }
    s_bass.init = (BassInitFn)BASS_PROC("BASS_Init");
    s_bass.pluginLoad = (BassPluginLoadFn)BASS_PROC("BASS_PluginLoad");
    s_bass.streamFile = (BassStreamFileFn)BASS_PROC("BASS_StreamCreateFile");
    s_bass.streamFree = (BassChanFn)BASS_PROC("BASS_StreamFree");
    s_bass.pause = (BassChanFn)BASS_PROC("BASS_ChannelPause");
    s_bass.stop = (BassChanFn)BASS_PROC("BASS_ChannelStop");
    s_bass.play = (BassPlayFn)BASS_PROC("BASS_ChannelPlay");
    s_bass.active = (BassActiveFn)BASS_PROC("BASS_ChannelIsActive");
    s_bass.getLength = (BassLenFn)BASS_PROC("BASS_ChannelGetLength");
    s_bass.getPos = (BassLenFn)BASS_PROC("BASS_ChannelGetPosition");
    s_bass.setPos = (BassSetPosFn)BASS_PROC("BASS_ChannelSetPosition");
    s_bass.b2s = (BassB2SFn)BASS_PROC("BASS_ChannelBytes2Seconds");
    s_bass.setSync = (BassSyncFn)BASS_PROC("BASS_ChannelSetSync");
    s_bass.error = (BassErrFn)BASS_PROC("BASS_ErrorGetCode");
    s_bass.streamUser = (BassStreamUserFn)BASS_PROC("BASS_StreamCreateFileUser");
    s_bass.freeAll = (BassErrFn)BASS_PROC("BASS_Free");
    if (!s_bass.init || !s_bass.streamFile || !s_bass.play || !s_bass.active || !s_bass.getLength ||
        !s_bass.getPos || !s_bass.setPos || !s_bass.b2s || !s_bass.streamFree || !s_bass.pause || !s_bass.error) {
        s_bass.state = -1;
        VLog(L"плеер: bass.dll без нужных функций");
        return false;
    }
    // (2 s of playback ahead, BASS's default 0.5: a navigator taking the processor - Navitel 73 %, HU sheet 30 - is
    // given it, our sound rides its peaks out; ~350 KB)
    typedef BOOL (WINAPI *BassSetConfigFn)(DWORD, DWORD);
    BassSetConfigFn setConfig = (BassSetConfigFn)BASS_PROC("BASS_SetConfig");
    if (setConfig)
        setConfig(0 /* BASS_CONFIG_BUFFER */, 2000);
    if (!s_bass.init(-1, 44100, 0, s_wnd, NULL)) {
        s_bass.state = -2;
        VLog(L"плеер: BASS_Init ошибка %d", s_bass.error());
        return false;
    }
    s_bass.initTick = GetTickCount();
    static const wchar_t* plugins[6] = { L"bass_aac.dll", L"bassflac.dll", L"bassalac.dll", L"bass_mpc.dll",
                                         L"bassopus.dll", L"basswv.dll" };
    int loaded = 0;
    for (int i = 0; i < 6 && s_bass.pluginLoad; i++) {
        _snwprintf(path, MAX_PATH, L"%s%s", dir, plugins[i]);
        if (GetFileAttributes(path) != 0xFFFFFFFF && s_bass.pluginLoad(path, BASS_UNICODE_F))
            loaded++;
    }
    _snwprintf(path, MAX_PATH, L"%stags.dll", dir);
    HMODULE tl = LoadLibrary(path);
    if (!tl && GetFileAttributes(path) != 0xFFFFFFFF)
        VLog(L"плеер: tags.dll не загрузилась, ошибка %u", (unsigned)GetLastError());
    if (tl) {
#ifdef UNDER_CE
        s_bass.tags = (TagsReadFn)GetProcAddress(tl, L"TAGS_Read");
#else
        s_bass.tags = (TagsReadFn)GetProcAddress(tl, "TAGS_Read");
#endif
    }
    s_bass.state = 1;
    VLog(L"плеер: BASS готов, плагинов %d, теги %s", loaded, s_bass.tags ? L"есть" : L"нет");
    return true;
}

static bool HasExt(const wchar_t* n, const wchar_t* const* ext, int count)   // its extension one of these
{
    const wchar_t* dot = wcsrchr(n, L'.');
    for (int i = 0; dot && i < count; i++)
        if (!_wcsicmp(dot, ext[i]))
            return true;
    return false;
}

// (.mp4 is the video's: in the music list a film played as sound only - 2026-10-21; audio-only MP4 is .m4a)
static bool IsAudioName(const wchar_t* n)
{
    static const wchar_t* const ext[13] = { L".mp3", L".mp2", L".mp1", L".ogg", L".wav", L".aac", L".m4a",
                                            L".flac", L".mpc", L".aif", L".aiff", L".opus", L".wv" };
    return HasExt(n, ext, 13);
}

// What the shell's GStreamer can open (its demuxers; the pictures by omxdecoder, see video.cpp).
static bool IsVideoName(const wchar_t* n)
{
    static const wchar_t* const ext[14] = { L".mp4", L".m4v", L".mov", L".3gp", L".avi", L".mkv", L".flv", L".wmv",
                                            L".asf", L".mpg", L".mpeg", L".ts", L".vob", L".rmvb" };
    return HasExt(n, ext, 14);
}

static void FreeNames(wchar_t** v, int* n)
{
    for (int i = 0; i < *n; i++)
        free(v[i]);
    *n = 0;
}

// Folder `dir` ("X\" form): subfolders (with "\" appended, when folders) and audio (or video) files, sorted.
static int ReadMusicDir(const wchar_t* dir, wchar_t** v, int cap, bool folders, int kind = 0)   // 0 audio, 1 video,
                                                                                               // 2 photos
{
    bool cut;   // (musdir.cpp: the folders read first and kept whole, the files in the room left)
    int n = DirList(dir, v, cap, folders, kind == 2 ? PicIsName : kind ? IsVideoName : IsAudioName, &cut);
    if (cut)
        _snwprintf(s_status, 96, L"показаны не все файлы папки (больше %d) - разложите их по папкам", cap);
    return n;
}

// The volumes that exist, as entries of a browser ("\SDMemory\" ...).
static int ReadVolumes(wchar_t** v)
{
#ifdef UNDER_CE
    static const wchar_t* vols[6] = { L"\\SDMemory\\", L"\\USBDisk\\", L"\\USBDevice\\", L"\\SDMMC\\",
                                      L"\\StorageFlash\\", L"\\ResidentFlash\\" };
#else
    static const wchar_t* vols[6] = { L"C:\\", L"D:\\", L"E:\\", L"F:\\", L"G:\\", L"H:\\" };
#endif
    int n = 0;
    for (int i = 0; i < 6; i++) {
        DWORD a = GetFileAttributes(vols[i]);
        if (a != 0xFFFFFFFF && (a & FILE_ATTRIBUTE_DIRECTORY)) {
            v[n] = (wchar_t*)malloc((wcslen(vols[i]) + 1) * sizeof(wchar_t));
            if (v[n])
                wcscpy(v[n++], vols[i]);
        }
    }
    return n;
}

// A media list opened on a folder ("" - the volumes): its names read anew (kind: ReadMusicDir's), the folder kept
static void ListOpenDir(const wchar_t* dir, wchar_t* keep, wchar_t** names, int* count, int cap, int kind)
{
    FreeNames(names, count);
    wcsncpy(keep, dir, MAX_PATH - 1);
    keep[MAX_PATH - 1] = 0;
    *count = keep[0] ? ReadMusicDir(keep, names, cap, true, kind) : ReadVolumes(names);
}

static void MusicOpenDir(const wchar_t* dir)
{
    s_musPage = 0;
    ListOpenDir(dir, s_musDir, s_mus, &s_musCount, kMusMax, 0);
}

// The track's own ID3 texts (v2, then v1 for what v2 lacks), their one-byte text 1251 or 866 as the encoding byte
// says (the user 2026-11-26: the stock shell shows them, ours did not - the tags library gives them as Latin-1). Only
// the tag's head read: a big picture before the texts leaves them to the tags library.
enum { kTagHeadMax = 256 * 1024 };

static void TagsOfFile(const wchar_t* path, TagTexts* t)
{
    HANDLE f = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return;
    unsigned char head[10], v1[128];
    DWORD got = 0;
    int size = ReadFile(f, head, 10, &got, NULL) ? Id3TagSize(head, (int)got) : 0;
    int n = size < kTagHeadMax ? size : kTagHeadMax;
    unsigned char* tag = n > 10 ? (unsigned char*)malloc(n) : NULL;
    if (tag) {
        memcpy(tag, head, 10);
        if (ReadFile(f, tag + 10, n - 10, &got, NULL))
            Id3Texts(tag, 10 + (int)got, t);
        free(tag);
    }
    if (SetFilePointer(f, -128, NULL, FILE_END) != 0xFFFFFFFF && ReadFile(f, v1, 128, &got, NULL) && got == 128)
        TagV1(v1, t);
    CloseHandle(f);
}

static void TagOwn(wchar_t* dst, const wchar_t* own)   // ours over the tags library's
{
    if (own[0]) {
        wcsncpy(dst, own, 95);
        dst[95] = 0;
    }
}

static void PlayerReadTags()
{
    s_tTitle[0] = s_tArtist[0] = s_tAlbum[0] = 0;
    TagTexts own;
    memset(&own, 0, sizeof(own));
    if (s_plCur >= 0)
        TagsOfFile(s_pl[s_plCur], &own);
    if (s_bass.tags && s_chan) {
        const char* t = s_bass.tags(s_chan, "%UTF8(%TITL)");
        if (t && *t)
            MultiByteToWideChar(CP_UTF8, 0, t, -1, s_tTitle, 96);
        t = s_bass.tags(s_chan, "%UTF8(%ARTI)");
        if (t && *t)
            MultiByteToWideChar(CP_UTF8, 0, t, -1, s_tArtist, 96);
        t = s_bass.tags(s_chan, "%UTF8(%IFV2(%ALBM,%ALBM,)%IFV2(%YEAR, · %YEAR,))");
        if (t && *t)
            MultiByteToWideChar(CP_UTF8, 0, t, -1, s_tAlbum, 96);
        TagText1251(s_tTitle);
        TagText1251(s_tArtist);
        TagText1251(s_tAlbum);
    }
    TagOwn(s_tTitle, own.title);
    TagOwn(s_tArtist, own.artist);
    if (own.album[0] || own.year[0])   // (as the tags library's "%ALBM · %YEAR")
        _snwprintf(s_tAlbum, 96, L"%s%s%s", own.album, own.album[0] && own.year[0] ? L" · " : L"", own.year);
    s_tAlbum[95] = 0;
    if (!s_tTitle[0] && s_plCur >= 0) {   // the file name without its extension (and its folders, "ИГРАТЬ ВСЁ")
        const wchar_t* fn = wcsrchr(s_pl[s_plCur], L'\\');
        wcsncpy(s_tTitle, fn ? fn + 1 : s_pl[s_plCur], 95);
        s_tTitle[95] = 0;
        wchar_t* dot = wcsrchr(s_tTitle, L'.');
        if (dot)
            *dot = 0;
    }
}

// Short tracks played round (HU 2026-10-24: files of a fraction of a second could not be stopped): a pause holds
// the end already posted (s_holdNext), and a tap just after a track ended is a pause, not a start from the beginning.
static volatile DWORD s_endTick;   // a track ended (BASS's thread)
static bool           s_holdNext;  // paused by the user: the next track not taken
static bool           s_musicHeld; // paused by the radio / Bluetooth taking over (OursQuiet), not by the user

static void CALLBACK PlayerEnd(DWORD, DWORD, DWORD, void*)
{
    s_endTick = GetTickCount();
    PostMessage(s_wnd, WM_APP_PLAYER, 0, 0);   // from BASS's thread: the window takes the next track
}

static void PlayerStopStream()
{
    if (s_chan) {
        s_bass.streamFree(s_chan);
        s_chan = 0;
    }
}

// The output renewed between tracks (VL15 2026-12-21: in three boots the track changes died ~51 min after BASS_Init -
// the end never came, a new stream never played; 2^27 samples at 44.1 kHz = 50.7 min - a counter in BASS CE or the
// wave driver, likely): past 40 min BASS freed and started again while nothing of ours plays (a short gap).
static bool BassRenew()
{
    if (!s_bass.freeAll || GetTickCount() - s_bass.initTick < 40 * 60000)
        return true;
    s_bass.freeAll();
    bool ok = s_bass.init(-1, 44100, 0, s_wnd, NULL) != 0;
    s_bass.initTick = GetTickCount();
    VLog(L"плеер: звуковой выход обновлён (40 мин с BASS_Init)%s", ok ? L"" : L" - BASS_Init НЕ удался");
    if (!ok)
        s_bass.state = -2;
    return ok;
}

// at: the place to start from, s (the remembered track's music.pos; musicpos.h MusicPosStart)
static bool PlayerPlay(int i, int at = 0)
{
    ResumeByUser();
    s_mediaLast = 1;
    if (!BassLoad() || i < 0 || i >= s_plCount)
        return false;
    s_holdNext = false;
    NetStop();
    VidPauseForAudio();
    AddonSoundTaken();
    PlayerStopStream();
    if (!BassRenew())
        return false;
    wchar_t path[MAX_PATH];
    _snwprintf(path, MAX_PATH, L"%s%s", s_plDir, s_pl[i]);
    s_plCur = i;
    s_plPos = PlayOrderFind(s_order, s_plCount, i);
    if (s_plPos < 0)
        s_plPos = 0;
    s_chan = s_bass.streamFile(FALSE, path, 0, 0, BASS_UNICODE_F);
    if (s_chan)
        EqAttach(s_chan, 0);   // the fine equalizer (flat when off)
    if (!s_chan) {
        int e = s_bass.error();
        _snwprintf(s_status, 96, L"не играет: %s (BASS %d)", s_pl[i], e);
        VLog(L"плеер: %s не открылся, BASS %d", path, e);
        return false;
    }
    if (s_bass.setSync)
        s_bass.setSync(s_chan, BASS_SYNC_END_F, 0, PlayerEnd, NULL);
    QWORD lenB = s_bass.getLength(s_chan, 0);
    int lenS = lenB != (QWORD)-1 ? (int)s_bass.b2s(s_chan, lenB) : 0;
    s_cfg.musicPos = MusicPosStart(at, lenS);
    if (s_cfg.musicPos) {
        s_bass.setPos(s_chan, (QWORD)((double)lenB * s_cfg.musicPos / lenS), 0);
        VLog(L"плеер: %s - с места %d:%02d", s_pl[i], s_cfg.musicPos / 60, s_cfg.musicPos % 60);
    }
    if (!s_bass.play(s_chan, FALSE))   // (VL15: the starts that failed left no trace)
        VLog(L"плеер: %s не запустился, BASS %d", s_pl[i], s_bass.error());
    MediaSource();
    PlayerReadTags();
    wcscpy(s_cfg.musicDir, s_plDir);
    wcsncpy(s_cfg.musicFile, s_pl[i], MAX_PATH - 1);
    s_cfg.musicFile[MAX_PATH - 1] = 0;
    CfgSoon(5000);   // (5 s: a run of "next" written once; the power goes without a word - the user 2026-12-04)
    return true;
}

// The playing order anew, the track playing first (the shuffle switched, a playlist loaded).
static void PlayerReorder()
{
    PlayOrderMake(s_order, s_plCount, s_plCur >= 0 ? s_plCur : 0, s_cfg.shuffle, GetTickCount());
    s_plPos = 0;
}

// The playlist = the audio files of `dir` (tree: with all its subfolders), starting with `file` (or the first; last:
// the last - "everything" going back a folder); at: `file` from that place, s (music.pos after a restart).
static bool PlayerLoadDir(const wchar_t* dir, const wchar_t* file, bool tree = false, bool last = false, int at = 0)
{
    FreeNames(s_pl, &s_plCount);
    wcsncpy(s_plDir, dir, MAX_PATH - 1);
    s_plDir[MAX_PATH - 1] = 0;
    s_cfg.musicTree = tree;
    bool cutTree = false;   // ("Играть всё": the first kPlMax by the paths - musdir.cpp DirTree)
    s_plCount = tree ? DirTree(s_plDir, s_pl, kPlMax, IsAudioName, 6, &cutTree) : ReadMusicDir(s_plDir, s_pl, kPlMax, false);
    if (cutTree)
        _snwprintf(s_status, 96, L"играют первые %d треков (по папкам)", kPlMax);
    s_plCur = -1;
    if (!s_plCount)
        return false;
    int start = last && !s_cfg.shuffle ? s_plCount - 1 : 0;
    bool found = false;
    for (int i = 0; file && i < s_plCount; i++)
        if (!_wcsicmp(s_pl[i], file)) {
            start = i;
            found = true;
        }
    s_plCur = start;
    PlayerReorder();
    return PlayerPlay(start, found ? at : 0);
}

static bool PlayerPlaying()
{
    return s_chan && s_bass.active(s_chan) == BASS_ACTIVE_PLAYING_F;
}

// The volume's root of a folder: "\SDMemory\" (CE), "C:\" (PC).
static void VolumeTop(const wchar_t* dir, wchar_t* top)
{
    int l = dir[0] == L'\\' ? 1 : 0;
    while (dir[l] && dir[l] != L'\\')
        l++;
    if (dir[l])
        l++;
    wcsncpy(top, dir, l);
    top[l] = 0;
}

// "Повтор всего": the next / previous folder of the volume with music (musdir.cpp DirStepWith), from its first / last.
static void PlayerOtherDir(int step)
{
    wchar_t top[MAX_PATH], next[MAX_PATH];
    VolumeTop(s_plDir, top);
    if (!DirStepWith(top, s_plDir, s_cfg.musicTree, step, IsAudioName, next) || !PlayerLoadDir(next, NULL, false, step < 0)) {
        VLog(L"плеер: «повтор всего» - другой папки с музыкой нет (%s)", s_plDir);
        PlayerStopStream();
        return;
    }
    VLog(L"плеер: «повтор всего» - папка %s", next);
}

// Next / previous along the playing order (the shuffle's: each track once round); past the ends as the repeat says
// (playorder.cpp PlayStepOf).
static void PlayerStep(int dir, bool automatic)
{
    if (!s_plCount)
        return;
    int k = PlayStepOf(s_plPos, s_plCount, dir, automatic, s_cfg.repeat);
    if (k == STEP_STOP) {   // (logged: VL11 2026-12-14 - the BT modem seemed to drop as the music ended)
        VLog(L"плеер: конец списка (повтор выкл.) - стоп, трек %d из %d", s_plPos + 1, s_plCount);
        PlayerStopStream();
    }
    else if (k < 0)
        PlayerOtherDir(k == STEP_NEXT_DIR ? 1 : -1);
    else
        PlayerPlay(s_order[k]);
}

static void PlayerPrev()
{
    // more than 3 s into the track: back to its start, like every player
    if (s_chan && s_bass.b2s(s_chan, s_bass.getPos(s_chan, 0)) > 3.0) {
        s_bass.setPos(s_chan, 0, 0);
        return;
    }
    PlayerStep(-1, false);
}

// pick: nothing to play - the list to choose from (the play button); MODE's media gives false (the user 2026-11-27:
// the volumes' list popped up and stayed through the next MODE presses)
static void PlayerToggle(bool pick = true)
{
    if (!BassLoad()) {
        wcscpy(s_status, s_bass.state == -1 ? L"нет bass.dll: папка bass рядом с VestaHome (см. «Медиа»)" : L"звук не запускается (BASS_Init)");
        return;
    }
    if (!s_chan) {   // nothing loaded: the last track, otherwise the list
        if ((!s_cfg.musicDir[0] ||
             !PlayerLoadDir(s_cfg.musicDir, s_cfg.musicFile, s_cfg.musicTree, false, s_cfg.musicPos)) && pick)
            Go(S_AUDIO_LIST, true);
        return;
    }
    s_musicHeld = false;   // the user's own play or pause from now on
    DWORD a = s_bass.active(s_chan);
    if (a == BASS_ACTIVE_PLAYING_F) {
        s_bass.pause(s_chan);
        s_holdNext = true;
    } else if (a == 0 && !s_holdNext && GetTickCount() - s_endTick < 1500) {
        s_holdNext = true;   // it had just ended (the next one coming): the tap meant a pause
    } else {
        s_holdNext = false;
        ResumeByUser();
        NetStop();
        VidPauseForAudio();
        s_bass.play(s_chan, a == 0);   // stopped at the end: from the start
        MediaSource();
    }
}

// Once a second: the track's place into the ini (musicpos.h: paused - at once, a long track playing - every minute).
static void PlayerPosTick()
{
    if (!s_chan || s_plCur < 0)
        return;
    QWORD lenB = s_bass.getLength(s_chan, 0), posB = s_bass.getPos(s_chan, 0);
    if (lenB == (QWORD)-1 || posB == (QWORD)-1)
        return;
    int pos = (int)s_bass.b2s(s_chan, posB);
    if (MusicPosSave(PlayerPlaying(), pos, s_cfg.musicPos, (int)s_bass.b2s(s_chan, lenB))) {
        s_cfg.musicPos = pos;
        CfgSoon(5000);
    }
}

static void PlayerSeek(int k)   // k of 20 along the bar
{
    if (!s_chan)
        return;
    QWORD len = s_bass.getLength(s_chan, 0);
    if (len && len != (QWORD)-1)
        s_bass.setPos(s_chan, len / 20 * k, 0);
}

// "1:42" of seconds.
static void Mmss(wchar_t* s, int n, double sec)
{
    int t = sec > 0 ? (int)sec : 0;
    _snwprintf(s, n, L"%d:%02d", t / 60, t % 60);
}

// The track for the screens: title, second line, position and length (s), false = nothing loaded.
static bool PlayerNow(wchar_t* title, wchar_t* sub, int n, double* pos, double* len)
{
    if (!s_chan)
        return false;
    wcsncpy(title, s_tTitle, n);
    title[n - 1] = 0;
    if (s_tArtist[0] && s_tAlbum[0])
        _snwprintf(sub, n, L"%s · %s", s_tArtist, s_tAlbum);
    else
        wcsncpy(sub, s_tArtist[0] ? s_tArtist : s_tAlbum, n);
    sub[n - 1] = 0;
    QWORD l = s_bass.getLength(s_chan, 0), p = s_bass.getPos(s_chan, 0);
    *len = l != (QWORD)-1 ? s_bass.b2s(s_chan, l) : 0;
    *pos = p != (QWORD)-1 ? s_bass.b2s(s_chan, p) : 0;
    return true;
}

// The orange play / pause circle with its action (the music's, the internet radio's): pause shown while it plays.
static void PlayDisc(HDC dc, int cx, int cy, int r, int isz, Action a, bool playing)
{
    bool down = Zone(cx - r, cy - r, 2 * r, 2 * r, a);
    Disc(dc, cx, cy, r, down ? kFacet : kOrange);
    Ico(dc, playing ? IC_PAUSE : IC_PLAY, cx - isz / 2, cy - isz / 2, isz, kInk);
}

static bool CoverArt(int x, int y, int s, int rad);             // (vh_cover.inc)

// The repeat's one button (the user 2026-12-04): dim - off; lit - everything; the track's - the arrows in a file, the
// folder's - in a folder (the user 2026-12-06; a skin without these pictures: the repeat with a badge "1" / a folder).
// A tap: the next mode (RepeatNext).
static void RepeatBtn(HDC dc, int x, int y, int size)
{
    Icon ic = s_cfg.repeat == RPT_ONE ? IC_REPEAT_ONE : s_cfg.repeat == RPT_FOLDER ? IC_REPEAT_DIR : IC_REPEAT;
    IconBtn(dc, ic, x, y, size, s_cfg.repeat ? kOrange : kDim, A_REPEAT);
    if (ic == IC_REPEAT || s_icons[ic][0].px)
        return;
    int cx = x + size - 2, cy = y + 4;
    Disc(dc, cx, cy, 12, kOrange);
    if (s_cfg.repeat == RPT_ONE)
        T(dc, cx, cy + 6, L"1", 15, kInk, 700, AL_MID);
    else
        Ico(dc, IC_FOLDER, cx - 8, cy - 8, 16, kInk);
}

// Media -> music: the cover, the track, the bar (a tap seeks), shuffle, previous,
// play/pause, next, repeat.
static void ScrAudio(HDC dc)
{
    Frame(dc, L"Медиа · Музыка");
    MediaTabs(dc, S_AUDIO, IC_LIST, A_SCREEN, S_AUDIO_LIST);
    if (!CoverArt(16, 124, 232, 20))
        Cover(dc, IC_MUSIC, 16, 124, 232);
    wchar_t title[96], sub[200], s[160];
    double pos = 0, len = 0;
    bool have = PlayerNow(title, sub, 96, &pos, &len);
    if (have) {
        const wchar_t* folder = s_plDir;   // the folder's own name
        int l = (int)wcslen(s_plDir);
        for (int i = l - 2; i >= 0; i--)
            if (s_plDir[i] == L'\\') {
                folder = s_plDir + i + 1;
                break;
            }
        _snwprintf(s, 160, L"ТРЕК %d ИЗ %d · %s", s_plCur + 1, s_plCount, folder);
        if (s[wcslen(s) - 1] == L'\\')
            s[wcslen(s) - 1] = 0;
        T(dc, 272, 150, s, 14, kMuted, 600, AL_START, 512);
        T(dc, 272, 192, title, 34, kText, 700, AL_START, 512);
        T(dc, 272, 222, sub, 20, kMuted, 400, AL_START, 512);
    } else if (s_bass.state < 0) {
        T(dc, 272, 170, L"Нет библиотеки звука", 22, kText, 700, AL_START, 512);
        if (s_bass.state == -1) {   // where it was looked for: the folder bass\ next to the exe
            wchar_t where[MAX_PATH + 16];
            _snwprintf(where, MAX_PATH + 16, L"нет %sbass\\bass.dll", s_dir);
            where[MAX_PATH + 15] = 0;
            T(dc, 272, 200, where, 15, kMuted, 400, AL_START, 512);
#ifdef UNDER_CE
            T(dc, 272, 224, L"Скопируйте папку bass из Tests\\SDMemory\\VestaHome", 15, kMuted, 400, AL_START, 512);
#else
            T(dc, 272, 224, L"ПК: BASS для Windows x86 (un4seen.com) в эту папку", 15, kMuted, 400, AL_START, 512);
#endif
        } else {
            T(dc, 272, 200, L"BASS_Init не удался — звук занят?", 16, kMuted, 400, AL_START, 512);
        }
    } else {
        wchar_t last[MAX_PATH] = L"—", folder[MAX_PATH] = L"";   // the last track (▶ goes on with it), "—" none
        if (s_cfg.musicFile[0]) {
            const wchar_t* fn = wcsrchr(s_cfg.musicFile, L'\\');
            wcscpy(last, fn ? fn + 1 : s_cfg.musicFile);
            wchar_t* dot = wcsrchr(last, L'.');
            if (dot && dot != last)
                *dot = 0;
            wcscpy(folder, s_cfg.musicDir);
            int fl = (int)wcslen(folder);
            if (fl && folder[fl - 1] == L'\\')
                folder[--fl] = 0;
            const wchar_t* dn = wcsrchr(folder, L'\\');
            if (dn)
                memmove(folder, dn + 1, (wcslen(dn + 1) + 1) * sizeof(wchar_t));
        }
        T(dc, 272, 192, last, 34, kText, 700, AL_START, 512);
        if (folder[0])
            T(dc, 272, 222, folder, 20, kMuted, 400, AL_START, 512);
    }
    int k = len > 0 ? (int)(pos * 512 / len) : 0;
    R(dc, 272, 248, 512, 8, 4, kLine);
    if (have) {
        R(dc, 272, 248, k > 8 ? k : 8, 8, 4, kOrange);
        Disc(dc, 272 + k, 252, 11, kText);
        for (int z = 0; z < 20; z++)   // tap anywhere along the bar
            Zone(272 + z * 512 / 20, 232, 512 / 20 + 1, 40, A_SEEK, z);
        Mmss(s, 16, pos);
        T(dc, 272, 282, s, 17, kMuted, 600);
        Mmss(s, 16, len);
        T(dc, 784, 282, s, 17, kMuted, 600, AL_END);
    }
    IconBtn(dc, IC_SHUFFLE, 290, 316, 40, s_cfg.shuffle ? kOrange : kDim, A_SHUFFLE);
    IconBtn(dc, IC_PREV, 392, 312, 48, kText, A_PREVTRK);
    PlayDisc(dc, 528, 336, 42, 48, A_PLAY, PlayerPlaying());
    IconBtn(dc, IC_FWD, 616, 312, 48, kText, A_NEXTTRK);
    RepeatBtn(dc, 726, 316, 40);
}

// The file lists' pages (music, video).
static int MusPages()
{
    int per = kMusRows * kMusCols;
    return s_musCount ? (s_musCount + per - 1) / per : 1;
}

// Media -> music -> list (design 0.6): the sources' pills stay on top (the round button goes back to the player),
// the path line ("‹" up, a tap on the path - the volumes; "Играть всё" at its right inside a folder), then the
// volumes, folders and audio files; a file plays its folder from it. Pages: a swipe and the dots.
static void ScrAudioList(HDC dc)
{
    if (!s_musCount && !s_musDir[0])
        MusicOpenDir(s_cfg.musicDir[0] && GetFileAttributes(s_cfg.musicDir) != 0xFFFFFFFF ? s_cfg.musicDir : L"");
    Frame(dc, L"Медиа · Музыка");
    MediaTabs(dc, S_AUDIO, IC_MUSIC, A_BACK, 0);
    if (s_musPage >= MusPages())
        s_musPage = MusPages() - 1;
    int right = 784;
    if (s_musDir[0]) {   // this folder and everything under it, in path order
        Button(dc, 604, 116, 180, 40, L"Играть всё", B_SEL, IC_PLAY, 15, 18, A_MALL);   // (6 px off the tabs)
        right = 588;
    }
    DirPath(dc, s_musDir, A_MUP, 0, 1, right);
    DirEntries(dc, s_musDir, s_mus, s_musCount, s_musPage, kMusRows, kMusCols, A_MFILE, IC_MUSIC,
               s_chan && s_plCur >= 0 && !_wcsicmp(s_plDir, s_musDir) ? s_pl[s_plCur] : NULL,
               L"Здесь нет папок и музыки");
    ListPages(dc, s_musPage, MusPages());
}

// A browser's folder ("X\" form) -> its parent; the volume root ("\SDMemory\" or "C:\") -> "" (the volumes).
static void ParentDir(wchar_t* d)
{
    int l = (int)wcslen(d);
    if (l && d[l - 1] == L'\\')
        d[--l] = 0;
    wchar_t* slash = wcsrchr(d, L'\\');
    // the volume root ("\SDMemory\" or "C:\") goes back to the volume list
    if (!slash || slash == d || (slash == d + 2 && d[1] == L':' && !d[3]))
        d[0] = 0;
    else
        slash[1] = 0;
}

static void MusicUp(bool toVolumes)
{
    if (toVolumes || !s_musDir[0]) {
        MusicOpenDir(L"");
        return;
    }
    wchar_t d[MAX_PATH];
    wcscpy(d, s_musDir);
    ParentDir(d);
    MusicOpenDir(d);
}

static void MusicPick(int i)
{
    if (i < 0 || i >= s_musCount)
        return;
    const wchar_t* n = s_mus[i];
    wchar_t d[MAX_PATH];
    if (n[wcslen(n) - 1] == L'\\') {   // a folder (or a volume)
        _snwprintf(d, MAX_PATH, L"%s%s", s_musDir, n);
        MusicOpenDir(d);
        return;
    }
    wchar_t file[MAX_PATH];
    wcsncpy(file, n, MAX_PATH - 1);
    file[MAX_PATH - 1] = 0;
    wcscpy(d, s_musDir);
    if (!BassLoad()) {
        wcscpy(s_status, s_bass.state == -1 ? L"нет bass.dll: папка bass рядом с VestaHome (см. «Медиа»)" : L"звук не запускается (BASS_Init)");
        return;
    }
    if (PlayerLoadDir(d, file))
        Back();
}
