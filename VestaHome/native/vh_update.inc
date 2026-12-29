// vh_update.inc - part of home.cpp (included there, in order): VestaHome updated from "О системе" (the user
// 2026-11-25: after a restart VestaHome had to be closed within 30 s or the installer found its files held). The
// installer on the SD card or USB disk (VestaHomeInstall\VestaHomeInstall.exe) tells its version and is signed by
// the author (VestaHomeInstall.sig; VestaCore vupdate.h); a newer one - a boot job on \SDMMC and a restart: the loader
// (VestaStub) runs the installer before VestaHome and its add-ons start, if the exe still has the SHA-256 checked here,
// and leaves its outcome in \SDMMC\VestaUpdate.res, shown here after.
// The set from the card (the PC program's VestaBundle\, 2026-12-04): its installer is taken first while the set is
// still to install (VestaCore UpdateSetPending: bundle.txt against its result.txt) - the same boot job puts VestaHome
// and the set's programs; the set's outcome (\SDMMC\VestaBundle.res) is shown once, the screen opened for it.
// The look, what "Обновить" puts, the job's and the outcomes' files: updcard.cpp; here the unit's paths, when to look,
// the status line and the screen.
#include "updarm.h"
#define WM_APP_UPDATE (WM_APP + 35)

enum { kUpdDirN = 3 };
static const wchar_t* const kUpdDirs[kUpdDirN] = { L"\\SDMemory\\VestaBundle\\", L"\\SDMemory\\VestaHomeInstall\\",
                                                   L"\\USBDevice\\VestaHomeInstall\\" };
static const wchar_t kUpdJob[] = L"\\SDMMC\\VestaUpdate.job";
static const wchar_t kUpdRes[] = L"\\SDMMC\\VestaUpdate.res";
static const wchar_t kSetRes[] = L"\\SDMMC\\VestaBundle.res";
static const wchar_t kLoader[] = L"\\ResidentFlash\\navigation\\app\\G3NavHMI.exe";   // VestaStub on the unit
static const wchar_t kSetOnly[] = L"\\SDMMC\\VestaBundle.only";   // the set's version: its programs alone (UPDGO_SET)

static const wchar_t kSetSeen[] = L"\\SDMMC\\VestaBundle.seen";   // the set offered at a card put in (UpdSeen)

static UpdState      s_upd;
static wchar_t       s_updLast[200];   // the last update's outcome (VestaUpdate.res), "" none
static wchar_t       s_setLast[600];   // the set's outcome (VestaBundle.res), "" none
static bool          s_setShow;        // the screen opened for it once the cards are looked at
static bool          s_updAuto;        // the look started by a card put in (UpdOnCard)
static char          s_updOffered[64]; // what that offered already this run ("" none): not again for the same
// The window over the update screen (the user 2026-12-25: the bar's line is small, nobody sees it)
enum UpdPop { UPDPOP_NONE, UPDPOP_WAIT, UPDPOP_READY, UPDPOP_SLOW, UPDPOP_FAIL };
static UpdPop        s_updPop;
static bool          s_updArmed;       // "Обновить" armed the boot install (UpdGo): the card must stay in

static void UpdCheckStart()
{
    if (UpdLookStart(kUpdDirs, kUpdDirN, s_wnd, WM_APP_UPDATE))
        s_upd.state = 1;
}

static void UpdMine(char* mine)   // our version (32)
{
    WideCharToMultiByte(CP_ACP, 0, VhVersion(), -1, mine, 32, NULL, NULL);
}

static int UpdVsMine()   // the card's version against ours (>0 newer)
{
    char mine[32];
    UpdMine(mine);
    return UpdateVersionCmp(s_upd.ver, mine);
}

static int UpdWhat()   // a signed installer of a newer VestaHome, or of a set still to install: what it puts (UPDGO_*)
{
    char mine[32];
    UpdMine(mine);
    return UpdCardWhat(&s_upd, mine);
}

static bool UpdReady()
{
    return UpdWhat() != UPDGO_NONE;
}

// A card put in (the timer's media check; the user 2026-12-06: "обновление предлагается если флешку вставить?"): the
// cards looked at; something to install there - its screen opened (UpdTaken), once a run for the same.
static void UpdOnCard()
{
    s_updAuto = true;
    UpdCheckStart();
}

static void UpdTaken()   // WM_APP_UPDATE: the look is done
{
    UpdLookTake(&s_upd);
    VLog(L"обновление: на карте %S%s%S, проверка %d", s_upd.ver[0] ? s_upd.ver : "-", s_upd.set[0] ? L", набор " : L"",
         s_upd.set, s_upd.result);
    char what[64];
    _snprintf(what, 63, "%s|%s", s_upd.ver, s_upd.set);
    what[63] = 0;
    bool offer = s_updAuto && UpdAutoOffer(UpdWhat(), UpdVsMine(), UpdSeen(kSetSeen, s_upd.set)) && s_screen != S_UPDATE && strcmp(what, s_updOffered);
    s_updAuto = false;
    if (offer) {
        strcpy(s_updOffered, what);
        if (UpdVsMine() == 0)   // (VestaHome the same: this set is offered once, "О системе" shows it still)
            UpdSeenPut(kSetSeen, s_upd.set);
        VLog(L"обновление: вставлена карта с %S - экран обновления открыт", what);
    }
    if (s_setShow || offer) {   // the set just installed: its outcome on the screen, once; or the card's offer
        s_setShow = false;
        Go(S_UPDATE, true);
        Redraw();
    }
}

// An old loader (stubcan.h): the installer opened as by hand - it puts the new loader too
static void UpdByHand()
{
    PROCESS_INFORMATION pi;
    bool run = CreateProcess(s_upd.exe, NULL, NULL, NULL, FALSE, 0, NULL, NULL, NULL, &pi) != 0;
    if (run) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    VLog(L"обновление: загрузчик старый (не знает задания) - установщик %s %s", s_upd.exe, run ? L"открыт" : L"не запустился");
    wcscpy(s_status, run ? L"загрузчик старый: открыт установщик, обновите в нём" : L"установщик не запустился");
    if (!run)
        s_updPop = UPDPOP_FAIL;
}

// At the start: our boot install still armed (the factory flag with our SwDnl.exe on the card: the silent update's
// loader part, or "Обновить" not followed by the restart) - its screen with the red line, the card to stay in.
static void UpdArmedLook()
{
    if (GetFileAttributes(L"\\ResidentFlash\\SwUpdate.flag") == 0xFFFFFFFF ||
        GetFileAttributes(L"\\SDMemory\\SwDnl.exe") == 0xFFFFFFFF)
        return;
    s_updArmed = true;
    s_updPop = UPDPOP_READY;
    VLog(L"обновление: установка при загрузке заряжена - экран обновления, карту не вынимать");
    Go(S_UPDATE, true);
    UpdCheckStart();
}

// The installer asked first (updarm.h): its loaders other than the unit's - it arms the boot install as the first one
// (Main.exe runs it in place of the shell: the loaders change too). What follows (UPDARM_*).
static int UpdArmAskShown()
{
    wcscpy(s_status, L"готовлю установку…");
    s_updPop = UPDPOP_WAIT;
    Redraw();
    UpdateWindow(s_wnd);
    bool started, finished;
    DWORD code;
    int what = UpdArmAsk(s_upd.exe, &started, &finished, &code);
    VLog(L"обновление: установщик vh-arm - %s, код %u -> %d", started ? (finished ? L"ответил" : L"90 с без ответа")
                                                             : L"не запустился", (unsigned)code, what);
    return what;
}

// "Обновить": the installer asked (UpdArmAsk) - the boot install armed (the loaders change), or the loader's boot job
// (VestaHome alone, or the set's programs alone: kSetOnly, the set's version in it - the installer's vh-silent leaves
// VestaHome and the loaders as they are); the user turns the unit off and on (kOffOn: no restart of ours), it installs
// before VestaHome starts.
static void UpdGo()
{
    int go = UpdWhat();
    if (go == UPDGO_NONE || s_updArmed)
        return;
    if (!UpdStubCan(kLoader)) {
        UpdByHand();
        return;
    }
    int arm = go == UPDGO_SET ? UPDARM_SILENT_ONLY : UpdArmAskShown();
    if (arm == UPDARM_ARMED || arm == UPDARM_UNKNOWN) {   // (unknown: it may arm yet - the card stays in all the same)
        s_updArmed = true;
        s_updPop = arm == UPDARM_ARMED ? UPDPOP_READY : UPDPOP_SLOW;
        VLog(L"обновление: до %S с загрузчиком - установка при загрузке, как первая", s_upd.ver);
        _snwprintf(s_status, 96, L"%s - установка пройдёт при загрузке", kOffOn);
        s_status[95] = 0;
        return;
    }
    if (!UpdJobPut(&s_upd, go, kUpdJob, kSetOnly)) {   // (on the disk at once: the MCU's reset is a power cut)
        wcscpy(s_status, L"не удалось записать задание обновления");
        s_updPop = UPDPOP_FAIL;
        return;
    }
    DeleteFile(kUpdRes);
    s_updPop = UPDPOP_READY;
    VLog(L"обновление: задание до %S%s%S (%s), просьба перезагрузить ГУ", s_upd.ver,
         go == UPDGO_SET ? L", только программы набора " : L"", go == UPDGO_SET ? s_upd.set : "", s_upd.exe);
    _snwprintf(s_status, 96, go == UPDGO_SET ? L"%s - поставятся программы набора" :
               arm == UPDARM_SILENT ? L"%s - обновление пройдёт при загрузке"
                                    : L"%s - обновится VestaHome, загрузчик прежний", kOffOn);
    s_status[95] = 0;
}

// The last update's outcome (the installer run by the loader): logged at the start, shown on the screen.
static void UpdResultLoad()
{
    if (!UpdLastText(kUpdRes, s_updLast, 200))
        return;
    VLog(L"обновление: %s", s_updLast);
}

// The set's outcome (the boot job or the loader's update): read once - the file deleted, the screen opened for it.
static void SetResultLoad()
{
    if (!UpdSetText(kSetRes, s_setLast, 600))
        return;
    DeleteFile(kSetRes);
    VLog(L"набор с карты: %s", s_setLast);
    s_setShow = true;
    UpdCheckStart();
}

static void UpdPopDraw(HDC dc)
{
    static const struct { const wchar_t *title, *text; } k[] = {
        { L"", L"" },
        { L"Готовлю установку…", L"Не перезагружайте ГУ: дождитесь сообщения, что можно." },
        { L"Готово: можно перезагружать", L"Зажмите крутилку громкости на 10 секунд. Обновление установится при загрузке." },
        { L"Подготовка затянулась", L"Подождите ещё минуту, затем зажмите крутилку громкости на 10 секунд." },
        { L"Обновление не подготовлено", L"Нажмите «Обновить» ещё раз. Не помогло — перезагрузите ГУ и повторите." } };
    bool fail = s_updPop == UPDPOP_FAIL;
    int top = Sheet(dc, 316);
    Ico(dc, fail || s_updPop == UPDPOP_SLOW ? IC_WARN : s_updPop == UPDPOP_WAIT ? IC_DOWN : IC_POWER, kSheetInX, top + 18, 56,
        fail ? kStop : kOrange);
    T(dc, kSheetInX + 72, top + 58, k[s_updPop].title, 32, kText, 700, AL_START, kSheetInW - 72);
    TWrap(dc, kSheetInX, top + 112, k[s_updPop].text, 24, kText, 400, kSheetInW, 2, 32);
    if (!fail)
        T(dc, kSheetInX, top + 190, L"НЕ ВЫНИМАЙТЕ КАРТУ ДО ПОЛНОЙ УСТАНОВКИ", 22, kStop, 700, AL_START, kSheetInW);
    if (s_updPop != UPDPOP_WAIT)
        Button(dc, kSheetInX + kSheetInW - 240, kSheetBtnY, 240, kSheetBtnH, L"Понятно", B_PRI, IC_NONE, 18, 0, A_UPDPOPOK);
}

static void ScrUpdate(HDC dc)
{
    Frame(dc, L"Обновление VestaHome");
    Panel(dc, 16, 68, 768, 344);
    T(dc, 40, 112, L"Установлена", 17, kMuted, 400);
    T(dc, 760, 112, VhVersion(), 17, kText, 700, AL_END);
    wchar_t s[200], v[40];
    MultiByteToWideChar(CP_ACP, 0, s_upd.ver, -1, v, 40);
    const wchar_t* line;
    COLORREF c = kText;
    if (s_updArmed) {
        line = L"Установка заряжена: пройдёт при следующей загрузке ГУ, вместе с загрузчиком VestaHome";
        c = kOrange;
    } else if (s_upd.state < 2) {
        line = L"Ищу установщик на SD-карте и флешке…";
    } else if (s_upd.result < 0 && s_upd.done[0]) {   // (the user 2026-12-28: "no installer" after the set went in)
        wchar_t dv[32];
        MultiByteToWideChar(CP_ACP, 0, s_upd.done, -1, dv, 32);
        _snwprintf(s, 200, L"Набор программ %s с этой карты уже установлен. Для другого ГУ запишите карту заново программой на ПК",
                   dv);
        line = s;
        c = kMuted;
    } else if (s_upd.result < 0) {
        line = L"Установщика нет: положите папку VestaHomeInstall из архива в корень SD-карты или флешки";
        c = kMuted;
    } else if (s_upd.result == UPDATE_NO_MARK || s_upd.result == UPDATE_NO_FILE) {
        line = L"VestaHomeInstall.exe на карте не читается или старый (без версии) — скачайте архив заново";
        c = kStop;
    } else if (s_upd.result != UPDATE_OK) {
        _snwprintf(s, 200, L"%s %s: %s", L"На карте", v, s_upd.result == UPDATE_NO_SIG ?
                   L"нет подписи VestaHomeInstall.sig — скопируйте папку из архива целиком" :
                   L"подпись не подходит — файл изменён, не запускаю");
        line = s;
        c = kStop;
    } else if (s_upd.set[0]) {   // the set from the card
        wchar_t sv[32];
        MultiByteToWideChar(CP_ACP, 0, s_upd.set, -1, sv, 32);
        int go = UpdWhat();
        _snwprintf(s, 200, L"Набор программ %s (VestaHome %s) — %s", sv, v, go == UPDGO_ALL ? L"можно установить" :
                   go == UPDGO_SET ? L"можно установить его программы; всё, что на ГУ новее, останется" :
                   L"VestaHome в нём старее установленного: запишите набор заново программой на ПК");
        line = s;
        c = go != UPDGO_NONE ? kOrange : kStop;
    } else {
        int cmp = UpdVsMine();
        _snwprintf(s, 200, L"На карте %s — %s", v, cmp > 0 ? L"новее, можно обновить" :
                   cmp == 0 ? L"та же версия" : L"старее установленной");
        line = s;
        c = cmp > 0 ? kOrange : kMuted;
    }
    T(dc, 40, 160, L"На карте", 17, kMuted, 400);
    TWrap(dc, 40, 196, line, 16, c, 400, 720, 3, 24);
    if (s_setLast[0])   // (the set's outcome over the last update's: the same run)
        TWrap(dc, 40, 250, s_setLast, 13, kMuted, 400, 720, 4, 17);
    else if (s_updLast[0])
        TWrap(dc, 40, 266, s_updLast, 14, kMuted, 400, 720, 2, 20);
    if (s_updPop != UPDPOP_NONE) {   // (over the buttons: they are not there under it)
        UpdPopDraw(dc);
        return;
    }
    bool ready = UpdReady() && !s_updArmed;
    if (ready || s_updArmed)   // (the user 2026-12-06: red, the card out before the end - the factory updater's screen)
        T(dc, 40, 288, L"НЕ ВЫНИМАЙТЕ КАРТУ ДО ПОЛНОЙ УСТАНОВКИ", 17, kStop, 700);
    TWrap(dc, 40, 318, s_updArmed ? L"Перезагрузите ГУ (зажмите крутилку громкости на 10 с): установка пройдёт при загрузке."
                                  : L"После «Обновить» перезагрузите ГУ (крутилка громкости 10 с): установка до запуска VestaHome.",
          13, kDim, 400, 720, 2, 18);
    Button(dc, 40, 338, 260, 56, L"Проверить снова", s_upd.state == 1 || s_updArmed ? B_DIS : B_N, IC_REFRESH, 15, 26,
           A_UPDCHECK);
    Button(dc, 316, 338, 444, 56, L"Обновить", ready ? B_SEL : B_DIS, IC_DOWN, 15, 26, A_UPDGO);
}
