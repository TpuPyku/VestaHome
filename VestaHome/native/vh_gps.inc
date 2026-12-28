// vh_gps.inc - part of home.cpp (included there, in order): GPS (VestaCore vgps), the CAN lines, the clock by GPS.

// ---- GPS: VestaCore (core/vgps.h) - the unit's NMEA port, shared with OSMapsCE: the first program reads it, the
// others take its data from shared memory ("VestaGPS"). The same stream carries the CAN module's '@' lines (car
// speed, steering angle, its version), parsed there too. Here: the monitor's sentence table and can.log, fed by
// the module's taps. The clock, the weather's place, the speed widget and the cameras use the state.
// PC test: gps.port=track.nmea plays a recording from the exe folder.
#include "vgps.h"
#include "vtask.h"   // VestaCore: the task manager's processes, windows and load
#define WM_APP_GPS (WM_APP + 10)
#define WM_APP_WX  (WM_APP + 11)
typedef GpsState Gps;

// ---- The navigators' NMEA port (2026-10-22, the user: "like GpsGate, only NMEA on COM6"): VestaNMEA.dll
// (VestaNMEA/native) gives the '$' lines of the GPS stream from VestaCore's shared memory. The registry and \Windows
// are new at every boot: the driver is copied into \Windows (RAM: the card's copy stays free for the installer) and
// registered again at each start, as a user-mode driver (udevice.exe) in a process group of its own - a fault of it
// takes no other driver along.
// The port's number is the user's (gps.nmeacom, 2026-10-24: Navitel kept COM7 from GpsGate and its autodetect
// only tried that one): COM5..COM9, COM6 by default.
static int   s_nmeaState;   // 0 off, 1 on, -1 failed (s_nmeaErr)
static DWORD s_nmeaErr;

#ifdef UNDER_CE
static HANDLE NmeaActive()   // its device when loaded: Drivers\Active\* with Key = Drivers\VestaNMEA
{
    HKEY act;
    if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, L"Drivers\\Active", 0, 0, &act) != ERROR_SUCCESS)
        return NULL;
    HANDLE h = NULL;
    wchar_t name[32];
    for (DWORD i = 0; !h; i++) {
        DWORD n = 32;
        if (RegEnumKeyEx(act, i, name, &n, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
            break;
        HKEY k;
        if (RegOpenKeyEx(act, name, 0, 0, &k) != ERROR_SUCCESS)
            continue;
        wchar_t key[64];
        DWORD sz = sizeof(key), type, hnd = 0;
        if (RegQueryValueEx(k, L"Key", NULL, &type, (BYTE*)key, &sz) == ERROR_SUCCESS &&
            !_wcsicmp(key, L"Drivers\\VestaNMEA")) {
            sz = sizeof(hnd);
            RegQueryValueEx(k, L"Hnd", NULL, &type, (BYTE*)&hnd, &sz);
            h = (HANDLE)hnd;
        }
        RegCloseKey(k);
    }
    RegCloseKey(act);
    return h;
}

static void RegStr(HKEY k, const wchar_t* name, const wchar_t* v)
{
    RegSetValueEx(k, name, 0, REG_SZ, (const BYTE*)v, (wcslen(v) + 1) * sizeof(wchar_t));
}

static void RegDw(HKEY k, const wchar_t* name, DWORD v)
{
    RegSetValueEx(k, name, 0, REG_DWORD, (const BYTE*)&v, sizeof(v));
}
#endif

#ifdef UNDER_CE
// Another device of that name already (HU 2026-10-25: COM7 failed with 1 in device.exe - the unit has a COM7 of its
// own, it seems): its registry key into owner, true when there is one and it is not ours.
static bool ComTaken(int index, wchar_t* owner, int cap)
{
    wchar_t want[8];
    _snwprintf(want, 8, L"COM%d:", index);
    owner[0] = 0;
    HKEY act;
    if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, L"Drivers\\Active", 0, 0, &act) != ERROR_SUCCESS)
        return false;
    wchar_t name[32];
    for (DWORD i = 0; !owner[0]; i++) {
        DWORD n = 32;
        if (RegEnumKeyEx(act, i, name, &n, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
            break;
        HKEY k;
        if (RegOpenKeyEx(act, name, 0, 0, &k) != ERROR_SUCCESS)
            continue;
        wchar_t dev[16], key[64];
        DWORD type, sz = sizeof(dev);
        if (RegQueryValueEx(k, L"Name", NULL, &type, (BYTE*)dev, &sz) == ERROR_SUCCESS && !_wcsicmp(dev, want)) {
            sz = sizeof(key);
            if (RegQueryValueEx(k, L"Key", NULL, &type, (BYTE*)key, &sz) != ERROR_SUCCESS)
                wcscpy(key, L"?");
            if (_wcsicmp(key, L"Drivers\\VestaNMEA")) {
                wcsncpy(owner, key, cap - 1);
                owner[cap - 1] = 0;
            }
        }
        RegCloseKey(k);
    }
    RegCloseKey(act);
    return owner[0] != 0;
}
#endif

static wchar_t s_nmeaOwner[64];   // the port's number taken by this driver (s_nmeaState -2)

static void NmeaPortSet(bool on)
{
#ifdef UNDER_CE
    HANDLE h = NmeaActive();
    if (!on) {
        if (h)
            VLog(L"порт NMEA: выключен (%s)", DeactivateDevice(h) ? L"выгружен" : L"не выгрузился");
        s_nmeaState = 0;
        return;
    }
    if (h) {   // loaded already (VestaHome started again; a new number: NmeaPortSet(false) first)
        s_nmeaState = 1;
        return;
    }
    if (ComTaken(s_cfg.nmeaCom, s_nmeaOwner, 64)) {
        s_nmeaState = -2;
        VLog(L"порт NMEA: COM%d уже занят (%s) - выберите другой номер", s_cfg.nmeaCom, s_nmeaOwner);
        return;
    }
    wchar_t src[MAX_PATH];
    _snwprintf(src, MAX_PATH, L"%sVestaNMEA.dll", s_dir);
    s_nmeaErr = 0;
    if (!CopyFile(src, L"\\Windows\\VestaNMEA.dll", FALSE) &&
        GetFileAttributes(L"\\Windows\\VestaNMEA.dll") == 0xFFFFFFFF) {   // (still held after a reload: the copy there)
        s_nmeaErr = GetLastError();
        VLog(L"порт NMEA: нет %s (%lu)", src, s_nmeaErr);
        s_nmeaState = -1;
        return;
    }
    {   // the DLL in this process first (HU 2026-10-25: 2 in udevice.exe, 1 in device.exe - does it load at all?)
        HMODULE m = LoadLibrary(L"\\Windows\\VestaNMEA.dll");
        DWORD le = m ? 0 : GetLastError();
        FARPROC init = m ? GetProcAddress(m, L"COM_Init") : NULL;
        DWORD size = 0;
        HANDLE f = CreateFile(L"\\Windows\\VestaNMEA.dll", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (f != INVALID_HANDLE_VALUE) {
            size = GetFileSize(f, NULL);
            CloseHandle(f);
        }
        VLog(L"порт NMEA: проба DLL здесь - %s (%lu), COM_Init %s; размер %lu Б", m ? L"загружена" : L"НЕ загружена", le,
             init ? L"есть" : L"нет", size);
        if (m)
            FreeLibrary(m);
    }
    HKEY k;
    DWORD disp;
    if (RegCreateKeyEx(HKEY_LOCAL_MACHINE, L"Drivers\\ProcGroup_0020", 0, NULL, 0, 0, NULL, &k, &disp) ==
        ERROR_SUCCESS) {   // its own udevice.exe (the firmware's groups 2 and 3 are the same but shared)
        RegStr(k, L"ProcName", L"udevice.exe");
        RegStr(k, L"ProcVolPrefix", L"$udevice");
        RegCloseKey(k);
    }
    // Where it runs, tried in turn (HU 2026-10-24-2: the user-mode group failed with 2 - no udevice.exe to start, it
    // seems): its own udevice.exe group, the firmware's group 3, then in device.exe itself (no Flags).
    static const DWORD kGroup[3] = { 0x20, 3, 0 };
    static const wchar_t* kWhere[3] = { L"своя группа udevice", L"группа 3 прошивки", L"в device.exe" };
    for (int i = 0; i < 3 && !h; i++) {
        if (RegCreateKeyEx(HKEY_LOCAL_MACHINE, L"Drivers\\VestaNMEA", 0, NULL, 0, 0, NULL, &k, &disp) != ERROR_SUCCESS)
            break;
        RegStr(k, L"Dll", L"VestaNMEA.dll");
        RegStr(k, L"Prefix", L"COM");
        RegDw(k, L"Index", s_cfg.nmeaCom);
        RegStr(k, L"FriendlyName", L"VestaHome NMEA port");
        if (kGroup[i]) {
            RegDw(k, L"Flags", 0x10);   // DEVFLAGS_LOAD_AS_USERPROC
            RegDw(k, L"UserProcGroup", kGroup[i]);
        } else {
            RegDeleteValue(k, L"Flags");
            RegDeleteValue(k, L"UserProcGroup");
        }
        RegCloseKey(k);
        h = ActivateDeviceEx(L"Drivers\\VestaNMEA", NULL, 0, NULL);
        s_nmeaErr = h ? 0 : GetLastError();
        VLog(L"порт NMEA: COM%d %s, %s (%lu)", s_cfg.nmeaCom, h ? L"загружен" : L"не загрузился", kWhere[i], s_nmeaErr);
    }
    s_nmeaState = h ? 1 : -1;
#else
    s_nmeaState = on ? 1 : 0;   // PC: the driver is the unit's only
    VLog(L"порт NMEA: ПК - только запомнено (%d)", on ? 1 : 0);
#endif
}

// ---- The USB modem (2026-10-24, VestaModem/native): its client driver copied into \Windows and its keys written -
// USBD reads them when a device comes, so the modem goes in after this. Only Huawei's stick for now: its CD-ROM mode
// (12D1:155B) and the modem (12D1:1506), whole devices (Default\Default); the registry is new at every boot, so it
// lasts until the unit restarts. With the modem in, the driver brings up its COM port from the third key (step 2,
// 2026-10-29): a TAPI modem for Unimodem (an external one: AT, ATE0V1&C1&D2, then ATDT*99#). The driver logs into
// VestaLogs\VestaModem_<boot>[_<date>].log. (its state: s_modemState, s_modemErr - in vh_diag.inc, which shows it)
static const wchar_t kModemLine[] = L"VestaModem USB";   // Unimodem's line: the RAS entry's device

static void ModemUsbSet()
{
#ifdef UNDER_CE
    static const wchar_t* kKeys[3] = { L"Drivers\\USB\\LoadClients\\4817_5467\\Default\\Default\\VestaModem",
                                       L"Drivers\\USB\\LoadClients\\4817_5382\\Default\\Default\\VestaModem",
                                       L"Drivers\\VestaModemCom" };
    wchar_t src[MAX_PATH];
    _snwprintf(src, MAX_PATH, L"%sVestaModem.dll", s_dir);
    s_modemErr = 0;
    if (!CopyFile(src, L"\\Windows\\VestaModem.dll", FALSE) &&
        GetFileAttributes(L"\\Windows\\VestaModem.dll") == 0xFFFFFFFF) {   // (loaded already: the copy there)
        s_modemErr = GetLastError();
        s_modemState = -1;
        VLog(L"USB-модем: нет %s (%lu)", src, s_modemErr);
        return;
    }
    for (int i = 0; i < 3; i++) {
        HKEY k;
        DWORD disp;
        LONG r = RegCreateKeyEx(HKEY_LOCAL_MACHINE, kKeys[i], 0, NULL, 0, 0, NULL, &k, &disp);
        if (r != ERROR_SUCCESS) {
            s_modemErr = r;
            s_modemState = -1;
            VLog(L"USB-модем: ключ %s - ошибка %ld", kKeys[i], r);
            return;
        }
        RegStr(k, L"DLL", L"VestaModem.dll");
        if (i == 2) {   // the COM port (no Index: the first free number)
            RegStr(k, L"Prefix", L"COM");
            RegStr(k, L"Tsp", L"Unimodem.dll");
            RegDw(k, L"DeviceType", 1);
            RegStr(k, L"FriendlyName", kModemLine);
        }
        RegCloseKey(k);
    }
    s_modemState = 1;
    VLog(L"USB-модем: драйвер зарегистрирован (Huawei 12D1:155B, 12D1:1506) - вставьте модем");
#else
    s_modemState = 1;   // PC: the driver is the unit's only
    VLog(L"USB-модем: ПК - только отмечено");
#endif
}

// ---- The phone by cable (2026-11-15, the user after sheet 38: "the driver for the modem and Android Auto can be built
// in"): VestaTether.dll (VestaHome's folder) copied into \Windows and its USBD keys written at the start - the list is
// VestaTether's (tetherreg.h, TetherProbe's too). The phone then goes to Android Auto while VestaAuto's screen is open,
// else its USB tethering is the network. Off: the keys deleted (a phone in keeps the driver till it is out).
#ifdef UNDER_CE
#include "../../VestaTether/native/tetherreg.h"
#endif

static void PhoneUsbSet(bool on)
{
#ifdef UNDER_CE
    if (!on) {
        TetherUnregister();
        VLog(L"телефон по USB: выключен (ключи драйвера убраны)");
        return;
    }
    wchar_t src[MAX_PATH];
    _snwprintf(src, MAX_PATH, L"%sVestaTether.dll", s_dir);
    DWORD err = TetherRegister(src, s_cfg.phoneAny);
    if (err)
        VLog(L"телефон по USB: драйвер не встал (%s, ошибка %lu)", src, err);
    else
        VLog(L"телефон по USB: драйвер зарегистрирован%s - Android Auto (экран VestaAuto) или USB-модем телефона",
             s_cfg.phoneAny ? L" (режим совместимости: любые марки)" : L"");
#else
    VLog(L"телефон по USB: ПК - только %s", on ? L"включено" : L"выключено");   // (the driver is the unit's only)
#endif
}

// Internet through it: RAS over the driver's COM port (the APN is the driver's: by the SIM's operator); the status -
// the driver's HKLM\Software\Vesta\Modem (Port, Rssi, Mode, Sim)
#define WM_APP_MODEM (WM_APP + 29)
#ifdef UNDER_CE
static HRASCONN      s_ras;
static HANDLE        s_rasEv;      // the dial's end (OnRasEvent): its result in s_rasEnd
static volatile DWORD s_rasEnd;

// The dial's steps, from RAS (WM_RASDIALEVENT; sheet 22: RAS 619 - at which step was unseen): each logged, the end
// to the dialling thread
static void OnRasEvent(DWORD state, DWORD err)
{
    static const wchar_t* const kStep[] = { L"порт открываю", L"порт открыт", L"модем звонит", L"модем соединился",
        L"все устройства", L"проверка", L"проверка: ответ", L"проверка ещё раз", L"обратный звонок", L"смена пароля",
        L"PPP: протоколы", L"PPP: скорость", L"проверка принята", L"проверка заново", L"проверено" };
    const wchar_t* step = state < sizeof(kStep) / sizeof(kStep[0]) ? kStep[state]
                        : state == RASCS_Connected ? L"в сети" : state == RASCS_Disconnected ? L"разъединён" : L"?";
    if (err)
        VLog(L"модем: RAS шаг %lu (%s) - ошибка %lu", state, step, err);
    else
        VLog(L"модем: RAS шаг %lu (%s)", state, step);
    if (err || state == RASCS_Connected || state == RASCS_Disconnected) {
        s_rasEnd = err ? err : state == RASCS_Connected ? 0 : ERROR_PORT_DISCONNECTED;
        SetEvent(s_rasEv);
    }
}

static int ModemDw(HKEY k, const wchar_t* name)
{
    DWORD v, type, size = sizeof(v);
    return RegQueryValueEx(k, name, NULL, &type, (BYTE*)&v, &size) == ERROR_SUCCESS && type == REG_DWORD ? (int)v : -1;
}
#endif

static void ModemGet(ModemInfo* m)
{
    memset(m, 0, sizeof(*m));
    m->rssi = m->mode = m->sim = -1;
#ifdef UNDER_CE
    HKEY k;
    if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, L"Software\\Vesta\\Modem", 0, 0, &k) == ERROR_SUCCESS) {
        DWORD type, size = sizeof(m->port) - sizeof(wchar_t);
        if (RegQueryValueEx(k, L"Port", NULL, &type, (BYTE*)m->port, &size) != ERROR_SUCCESS || type != REG_SZ)
            m->port[0] = 0;
        m->rssi = ModemDw(k, L"Rssi");
        m->mode = ModemDw(k, L"Mode");
        m->sim = ModemDw(k, L"Sim");
        RegCloseKey(k);
    }
    if (!s_ras)
        return;
    RASCONNSTATUS st;
    memset(&st, 0, sizeof(st));
    st.dwSize = sizeof(st);
    m->online = !RasGetConnectStatus(s_ras, &st) && st.rasconnstate == RASCS_Connected;
    if (!m->online) {   // the link went (the modem out, the network)
        VLog(L"модем: связь пропала (состояние %d)", (int)st.rasconnstate);
        RasHangUp(s_ras);
        s_ras = NULL;
    }
#endif
}

#ifdef UNDER_CE
// A command to the modem through its COM port (free before RAS takes it, and after): its answer (empty: none)
static wchar_t s_modemPort[16];   // the port of the last dial (the answers after a failed one)

static void ModemAsk(const wchar_t* port, const char* cmd, char* ans, int cap)
{
    ans[0] = 0;
    HANDLE h = CreateFile(port, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        VLog(L"модем: порт %s не открылся (%lu)", port, GetLastError());
        return;
    }
    COMMTIMEOUTS to = { 0, 0, 2000, 0, 1000 };
    SetCommTimeouts(h, &to);
    DWORD n = 0;
    WriteFile(h, cmd, (DWORD)strlen(cmd), &n, NULL);
    ReadFile(h, ans, cap - 1, &n, NULL);
    ans[n < (DWORD)cap ? n : cap - 1] = 0;
    CloseHandle(h);
    for (char* p = ans; *p; p++)   // (one line in the log)
        if (*p == '\r' || *p == '\n')
            *p = ' ';
}

static void ModemTell(const wchar_t* port, const char* cmd)   // asked, the answer into the log (HU 2026-10-31: RAS 679)
{
    char ans[96];
    ModemAsk(port, cmd, ans, sizeof(ans));
    VLog(L"модем: %.*S -> %S", (int)strlen(cmd) - 1, cmd, ans[0] ? ans : "нет ответа");
}

// The chosen APN onto the modem: AT+CGDCONT - the dial's *99# uses it. By the SIM (netOp 0): the driver set its own.
static void ModemApnSet(const wchar_t* port)
{
    char apn[64], cmd[96], ans[64];
    WideCharToMultiByte(CP_ACP, 0, s_cfg.netApn, -1, apn, sizeof(apn), NULL, NULL);
    if (!s_cfg.netOp || !MdmApnCommand(apn, cmd, sizeof(cmd)))
        return;
    ModemAsk(port, cmd, ans, sizeof(ans));
    VLog(L"модем: APN %S - %S", apn, strstr(ans, "OK") ? "OK" : "нет ответа OK");
}

// The current dialing location's area code and country into the entry: the call is local, its format "G" the
// number as it is (HU 2026-11-03: RAS 679 every time - the modem got ATDT8,10,0*99#: the entry's country code 0
// against the location's 7 made it an international call by its format "8,10,EFG", the network answered "Bearer
// capability not authorized"; RASEO_DialAsLocalCall alone did not change it)
// The location under root (HKCU on the unit - its HKLM copy is the image's default, HU 2026-11-03: not there
// at run time); name: the current one's number
static bool ModemDialAt(HKEY root, wchar_t* name, RASENTRY* e)
{
    HKEY k;
    DWORD cur = 0, type, sz = sizeof(cur);
    wchar_t loc[160];
    if (RegOpenKeyEx(root, L"ControlPanel\\Dial", 0, 0, &k) != ERROR_SUCCESS)
        return false;
    RegQueryValueEx(k, L"CurrentLoc", NULL, &type, (BYTE*)&cur, &sz);
    RegCloseKey(k);
    swprintf(name, L"%lu", cur);
    if (RegOpenKeyEx(root, L"ControlPanel\\Dial\\Locations", 0, 0, &k) != ERROR_SUCCESS)
        return false;
    sz = sizeof(loc);
    bool ok = RegQueryValueEx(k, name, NULL, &type, (BYTE*)loc, &sz) == ERROR_SUCCESS &&
              DialLocation(loc, sz / sizeof(wchar_t), e->szAreaCode, RAS_MaxAreaCode + 1, &e->dwCountryCode);
    RegCloseKey(k);
    return ok;
}

static void CALLBACK ModemLineCb(DWORD, DWORD, DWORD, DWORD, DWORD, DWORD)
{
}

// The dialling location "0" ("Car": every format the number as it is) made the current one through TAPI (HU
// 2026-11-04: with location "1" and its country 7 and area 095 in the entry RAS still dialled "8,095*99#" - a
// long-distance call: NO CARRIER, 679). coredll's TAPI taken at run time.
static void ModemCarLocation()
{
    typedef LONG (WINAPI *InitFn)(HLINEAPP*, HINSTANCE, LINECALLBACK, LPCWSTR, LPDWORD);
    typedef LONG (WINAPI *SetLocFn)(HLINEAPP, DWORD);
    typedef LONG (WINAPI *ShutFn)(HLINEAPP);
    HMODULE m = GetModuleHandle(L"coredll.dll");
    InitFn init = (InitFn)GetProcAddress(m, L"lineInitialize");
    SetLocFn set = (SetLocFn)GetProcAddress(m, L"lineSetCurrentLocation");
    ShutFn shut = (ShutFn)GetProcAddress(m, L"lineShutdown");
    HLINEAPP h = 0;
    DWORD n = 0;
    LONG r = init && set && shut ? init(&h, GetModuleHandle(NULL), ModemLineCb, L"VestaHome", &n) : -1;
    if (!r) {
        r = set(h, 0);
        shut(h);
    }
    VLog(L"модем: правила набора «0» (Car) через TAPI - %ld", r);
}

static void ModemDialHere(RASENTRY* e)
{
    wchar_t name[12] = L"?";
    if (!ModemDialAt(HKEY_CURRENT_USER, name, e) && !ModemDialAt(HKEY_LOCAL_MACHINE, name, e)) {
        VLog(L"модем: правила набора «%s» не прочитаны - номер как есть", name);
        return;
    }
    e->dwCountryID = e->dwCountryCode;
    e->dwfOptions |= RASEO_UseCountryAndAreaCodes;
    VLog(L"модем: правила набора «%s»: страна %lu, код %s - звонок местный", name, e->dwCountryCode, e->szAreaCode);
}

static DWORD WINAPI ModemDial(LPVOID)
{
    RASENTRY e;
    memset(&e, 0, sizeof(e));
    e.dwSize = sizeof(e);
    // the internet through it (Wi-Fi's route stays for its own net); dialled as a local call (ModemDialHere)
    e.dwfOptions = RASEO_RemoteDefaultGateway | RASEO_DialAsLocalCall;
    ModemCarLocation();
    ModemDialHere(&e);
    e.dwfNetProtocols = RASNP_Ip;
    e.dwFramingProtocol = RASFP_Ppp;
    wcscpy(e.szLocalPhoneNumber, L"*99#");
    wcscpy(e.szDeviceType, RASDT_Modem);
    wcscpy(e.szDeviceName, kModemLine);
    DWORD r = RasSetEntryProperties(NULL, L"VestaModem", &e, sizeof(e), NULL, 0);
    HRASCONN c = NULL;
    if (!r) {
        RASDIALPARAMS p;
        memset(&p, 0, sizeof(p));
        p.dwSize = sizeof(p);
        wcscpy(p.szEntryName, L"VestaModem");
        wcsncpy(p.szUserName, s_cfg.netUser, UNLEN);
        wcsncpy(p.szPassword, s_cfg.netPass, PWLEN);
        if (!s_rasEv)
            s_rasEv = CreateEvent(NULL, FALSE, FALSE, NULL);
        ResetEvent(s_rasEv);
        r = RasDial(NULL, NULL, &p, 0xFFFFFFFF, s_wnd, &c);   // (the window told each step: OnRasEvent)
        if (!r)
            r = WaitForSingleObject(s_rasEv, 120000) == WAIT_OBJECT_0 ? s_rasEnd : ERROR_TIMEOUT;
    }
    if (r && c) {
        RasHangUp(c);
        c = NULL;
    }
    s_ras = c;
    s_rasErr = r;
    if (r) {
        VLog(L"модем: дозвон *99# - ошибка RAS %lu", r);
        ModemTell(s_modemPort, "AT+CEER\r");   // the network's reason (27 the APN unknown, 33 no data on the SIM...)
    } else
        VLog(L"модем: в сети");
    InterlockedExchange((LONG*)&s_rasBusy, 0);
    PostMessage(s_wnd, WM_APP_MODEM, 0, 0);
    return 0;
}
#endif

static bool s_netHeld;   // hung up by hand: not dialled by itself till the modem is out and in again

static bool ModemShown(bool* online)   // the top bar's mark: the modem in (its COM port), online
{
    ModemInfo m;
    ModemGet(&m);
    *online = m.online;
    return m.port[0] != 0;
}

static void ModemNet()   // the diagnostics' button: the driver registered, then dial / hang up
{
    if (s_modemState <= 0) {
        ModemUsbSet();
        return;
    }
    if (s_rasBusy)
        return;
    ModemInfo m;
    ModemGet(&m);
#ifdef UNDER_CE
    if (s_ras) {
        RasHangUp(s_ras);
        s_ras = NULL;
        s_netHeld = true;
        VLog(L"модем: отключено");
        return;
    }
    if (!m.port[0]) {
        VLog(L"модем: нет COM-порта модема (вставлен? см. журнал VestaModem_*.log)");
        return;
    }
    if (!DialReady(m.rssi, m.mode, m.sim)) {   // (HU 2026-11-05: dialled at "99, 0" - hung for good)
        s_netWait = m.sim != 255;
        VLog(L"модем: ищет сеть (сигнал %d, сеть %d, SIM %d) - подключу, когда найдёт", m.rssi, m.mode, m.sim);
        return;
    }
    s_netWait = false;
    VLog(L"модем: дозвон через %s (сигнал %d, сеть %d, SIM %d)", m.port, m.rssi, m.mode, m.sim);
    s_netHeld = false;
    wcsncpy(s_modemPort, m.port, 15);
    s_modemPort[15] = 0;
    ModemApnSet(m.port);
    ModemTell(m.port, "AT+CGATT?\r");   // the packet service: attached?
    ModemTell(m.port, "AT+CGREG?\r");
    s_rasErr = 0;
    s_rasBusy = 1;
    HANDLE t = CreateThread(NULL, 0, ModemDial, NULL, 0, NULL);
    if (t)
        CloseHandle(t);
    else
        s_rasBusy = 0;
#else
    VLog(L"модем: ПК - дозвона нет");
#endif
}

// The switch flips at once, the work (up to some seconds: three ways tried) in a thread of its own; a failure turns
// the setting off again (WM_APP_NMEA). reload: off first (a new number).
#define WM_APP_NMEA (WM_APP + 28)
static volatile LONG s_nmeaBusy;
static bool s_nmeaWant, s_nmeaReload;

static DWORD WINAPI NmeaThread(LPVOID)
{
    if (s_nmeaReload)
        NmeaPortSet(false);
    NmeaPortSet(s_nmeaWant);
    InterlockedExchange((LONG*)&s_nmeaBusy, 0);
    PostMessage(s_wnd, WM_APP_NMEA, s_nmeaWant && s_nmeaState <= 0, 0);
    return 0;
}

static void NmeaPortStart(bool on, bool reload)
{
    if (InterlockedExchange((LONG*)&s_nmeaBusy, 1))
        return;   // (one at a time: the switch shows the setting, the result comes with WM_APP_NMEA)
    s_nmeaWant = on;
    s_nmeaReload = reload;
    HANDLE t = CreateThread(NULL, 0, NmeaThread, NULL, 0, NULL);
    if (t)
        CloseHandle(t);
    else
        NmeaThread(NULL);
}

// The stream (G3NavHMI: rn2::CanMessageParser on COM4, a copy of COM3, 115200): '$' = NMEA, '@' = the CAN
// module ("@,<speed km/h>,<version>*hh", "@ANG,<steering angle | null>,*hh"). The monitor counts every type and
// can record the stream (can.log next to the exe): raw bytes while this program reads the port, the checked
// lines while another one does.
struct Sentence {
    char  name[12];              // "$GPRMC", "@", "@ANG"...
    DWORD count, tick;
    char  last[100];             // the last one, cut
};
enum { kSentMax = 24, kCanLogMax = 2 * 1024 * 1024 };
static Sentence s_sent[kSentMax];  // under s_gpsCs
static int      s_sentCount;
static DWORD    s_streamBin;                 // bytes outside printable ASCII and CR/LF (while we read the port)
static volatile DWORD s_rawTick;             // when the module last handed raw bytes (we read the port)
static HANDLE   s_canLog = INVALID_HANDLE_VALUE;   // the stream's record, opened by the monitor (on: not INVALID)
static DWORD    s_canLogBytes;               // put into the record (its buffer)
static CanBuf   s_canBuf;                    // under s_gpsCs: written to the card by CanLogThread (canbuf.h)
static HANDLE   s_canLogStop, s_canLogThread;
static int      s_canMarks;
static CRITICAL_SECTION s_gpsCs;           // the table and can.log

static bool GpsFresh(const Gps& g, DWORD ms)
{
    return g.valid && GetTickCount() - g.fixTick < ms;
}

// Where the unit is (placepick.h): a fix newer than freshMs, else the last place, else the home point.
static int HerePlace(DWORD freshMs, double* lat, double* lon)
{
    Gps g;
    GpsGet(&g);
    bool fix = GpsFresh(g, freshMs) && (g.lat != 0 || g.lon != 0);
    return PlacePick(fix, g.lat, g.lon, s_cfg.lastLat, s_cfg.lastLon, s_cfg.homeLat, s_cfg.homeLon, lat, lon);
}

static void CfgSoon(DWORD wait = 60000);   // (vh_mcu.inc)
// Each second: a fresh fix 2 km and more from the place kept - kept (the ini written within a minute).
static void PlaceRemember()
{
    Gps g;
    GpsGet(&g);
    if (!GpsFresh(g, 10000) || (g.lat == 0 && g.lon == 0) || !PlaceMoved(s_cfg.lastLat, s_cfg.lastLon, g.lat, g.lon))
        return;
    s_cfg.lastLat = g.lat;
    s_cfg.lastLon = g.lon;
    CfgSoon();
}

static bool GpsHasFix()
{
    Gps g;
    GpsGet(&g);
    return GpsFresh(g, 5000);
}

// Counts a sentence by its first field.
static void NoteSentence(const char* s)
{
    char name[12];
    int n = 0;
    while (s[n] && s[n] != ',' && s[n] != '*' && n < 11) {
        name[n] = (unsigned char)s[n] < 0x20 || (unsigned char)s[n] > 0x7E ? '?' : s[n];
        n++;
    }
    name[n] = 0;
    EnterCriticalSection(&s_gpsCs);
    int i = 0;
    while (i < s_sentCount && strcmp(s_sent[i].name, name))
        i++;
    if (i == s_sentCount && s_sentCount < kSentMax) {
        memset(&s_sent[i], 0, sizeof(Sentence));
        strcpy(s_sent[i].name, name);
        s_sentCount++;
    }
    if (i < s_sentCount) {
        s_sent[i].count++;
        s_sent[i].tick = GetTickCount();
        int k = 0;
        for (; s[k] && k < (int)sizeof(s_sent[i].last) - 1; k++)
            s_sent[i].last[k] = (unsigned char)s[k] < 0x20 || (unsigned char)s[k] > 0x7E ? '.' : s[k];
        s_sent[i].last[k] = 0;
    }
    LeaveCriticalSection(&s_gpsCs);
}

// The stream into can.log, up to 2 MB: the material for decoding what the CAN module sends. Only changes: a line
// the same as the last written one of its type (the text before the first comma) is left out - "@ANG" alone comes
// ~100 times a second. Marks ("#MARK n uptime") are put in from the monitors when something is done in the car.
struct CanLast {
    char key[12];
    char line[100];
};
static CanLast  s_canLast[kSentMax];   // under s_gpsCs
static int      s_canLastCount;
static char     s_canPart[128];        // a raw line not finished yet
static int      s_canPartLen;

// Into the record's buffer (the card written by CanLogThread); the record full - it ends.
static void CanLogWrite(const char* buf, DWORD len)
{
    EnterCriticalSection(&s_gpsCs);
    if (s_canLog != INVALID_HANDLE_VALUE) {
        if (s_canLogBytes + len > kCanLogMax)
            s_canLog = INVALID_HANDLE_VALUE;   // (the thread writes the rest and closes the file)
        else if (CanBufPut(&s_canBuf, buf, (int)len))
            s_canLogBytes += len;
    }
    LeaveCriticalSection(&s_gpsCs);
}

// The record's writer: once a second all the buffer to the card, outside the lock (the port's thread and the
// screen never wait for the card). Ends when the record does (stopped, full, a write failed): the rest, then closed.
static char s_canOut[kCanBufMax];

static bool CanLogFlush(HANDLE file)
{
    EnterCriticalSection(&s_gpsCs);
    int n = CanBufTake(&s_canBuf, s_canOut);
    LeaveCriticalSection(&s_gpsCs);
    DWORD w = 0;
    return !n || (WriteFile(file, s_canOut, n, &w, NULL) && w == (DWORD)n);
}

static DWORD WINAPI CanLogThread(LPVOID file)
{
    bool ok = true;
    while (ok && WaitForSingleObject(s_canLogStop, 1000) == WAIT_TIMEOUT && s_canLog == (HANDLE)file)
        ok = CanLogFlush((HANDLE)file);
    ok = ok && CanLogFlush((HANDLE)file);
    EnterCriticalSection(&s_gpsCs);
    if (s_canLog == (HANDLE)file)
        s_canLog = INVALID_HANDLE_VALUE;       // (a write failed: the record ends)
    LeaveCriticalSection(&s_gpsCs);
    CloseHandle((HANDLE)file);
    VLog(L"can.log: закрыт, %u байт%s, потеряно %u", (unsigned)s_canLogBytes, ok ? L"" : L" (ошибка записи на карту)",
         s_canBuf.lost);
    return 0;
}

// The writer of the record before: ended (its file closed) before a new one starts.
static void CanLogJoin()
{
    if (!s_canLogThread)
        return;
    SetEvent(s_canLogStop);
    WaitForSingleObject(s_canLogThread, 10000);
    CloseHandle(s_canLogThread);
    CloseHandle(s_canLogStop);
    s_canLogThread = s_canLogStop = NULL;
}

// One line (no CR/LF) into can.log, unless it repeats the last one of its type.
static void CanLogLine(const char* s, int len)
{
    char key[12];
    int n = 0;
    while (n < len && s[n] != ',' && s[n] != '*' && n < 11) {
        key[n] = s[n];
        n++;
    }
    key[n] = 0;
    EnterCriticalSection(&s_gpsCs);
    if (s_canLog != INVALID_HANDLE_VALUE && len > 0) {
        int i = 0;
        while (i < s_canLastCount && strcmp(s_canLast[i].key, key))
            i++;
        if (i == s_canLastCount && s_canLastCount < kSentMax) {
            strcpy(s_canLast[i].key, key);
            s_canLast[i].line[0] = 0;
            s_canLastCount++;
        }
        bool same = false;
        if (i < s_canLastCount) {
            CanLast& c = s_canLast[i];
            same = len < (int)sizeof(c.line) && (int)strlen(c.line) == len && !memcmp(c.line, s, len);
            if (!same) {
                int k = len < (int)sizeof(c.line) - 1 ? len : (int)sizeof(c.line) - 1;
                memcpy(c.line, s, k);
                c.line[k] = 0;
            }
        }
        if (!same) {
            CanLogWrite(s, (DWORD)len);
            CanLogWrite("\r\n", 2);
        }
    }
    LeaveCriticalSection(&s_gpsCs);
}

// Raw bytes (we read the port): cut into lines for CanLogLine.
static void CanLogRaw(const char* buf, DWORD len)
{
    EnterCriticalSection(&s_gpsCs);
    if (s_canLog != INVALID_HANDLE_VALUE) {
        for (DWORD i = 0; i < len; i++) {
            char c = buf[i];
            if (c == '\n' || c == '\r') {
                CanLogLine(s_canPart, s_canPartLen);
                s_canPartLen = 0;
                continue;
            }
            if (s_canPartLen == (int)sizeof(s_canPart)) {   // too long for a line of the module: as it is
                CanLogLine(s_canPart, s_canPartLen);
                s_canPartLen = 0;
            }
            s_canPart[s_canPartLen++] = c;
        }
    }
    LeaveCriticalSection(&s_gpsCs);
}

static void CanLogStart()
{
    wchar_t path[MAX_PATH];
    if (!LogDir(path, s_dir)) {   // records go only to the SD card / USB disk
        wcscpy(s_status, L"нет SD-карты или USB-диска для записи");
        return;
    }
    wcscat(path, L"can.log");
    HANDLE f = CreateFile(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    wcscpy(s_status, f != INVALID_HANDLE_VALUE ? L"запись потока в can.log" : L"can.log не создаётся");
    if (f == INVALID_HANDLE_VALUE)
        return;
    EnterCriticalSection(&s_gpsCs);
    s_canLogBytes = 0;
    s_canMarks = 0;
    s_canLastCount = 0;
    s_canPartLen = 0;
    s_canBuf.n = 0;
    s_canBuf.lost = 0;
    s_canLog = f;
    LeaveCriticalSection(&s_gpsCs);
    s_canLogStop = CreateEvent(NULL, FALSE, FALSE, NULL);
    s_canLogThread = CreateThread(NULL, 0, CanLogThread, f, 0, NULL);
    SetThreadPriority(s_canLogThread, THREAD_PRIORITY_BELOW_NORMAL);
}

static void CanLogToggle()
{
    bool on = s_canLog != INVALID_HANDLE_VALUE;
    if (on) {
        EnterCriticalSection(&s_gpsCs);
        s_canLog = INVALID_HANDLE_VALUE;
        LeaveCriticalSection(&s_gpsCs);
        _snwprintf(s_status, 96, L"запись остановлена: can.log, %u КБ", (unsigned)(s_canLogBytes / 1024));
    }
    CanLogJoin();   // (the rest written, the file closed)
    if (!on)
        CanLogStart();
    VLog(L"can.log: %s", s_canLog != INVALID_HANDLE_VALUE ? L"запись" : L"стоп");
}

// The module's taps (its thread): raw bytes while this program reads the port, every checked line always.
static void GpsTapRaw(const char* buf, DWORD len)
{
    s_rawTick = GetTickCount();
    for (DWORD i = 0; i < len; i++) {
        unsigned char c = (unsigned char)buf[i];
        if (c > 0x7E || (c < 0x20 && c != '\r' && c != '\n'))
            s_streamBin++;
    }
    CanLogRaw(buf, len);
}

static void GpsTapLine(const char* line)
{
    NoteSentence(line);
    if (GetTickCount() - s_rawTick > 2000)   // another program reads the port: record its lines
        CanLogLine(line, (int)strlen(line));
}

static void GpsLogLine(const char* line)
{
    VLog(L"%S", line);
}

// The port's speed. "0" = as the stock shell set it - but without the shell (VestaStub in its place) nobody sets
// it: COM4 / COM5 are copies of COM3 (VirtualSerial) whose speed is COM3's, left at its default, and no NMEA came
// (HU 2026-10-27: COM5 silent, data only after the search picked COM3 at 115200). Then the CAN module's 115200.
// The port read (the user 2026-10-27: VestaHome on COM4, CityGuide keeps its default COM5 - its default.ini:
// subset_COM_port=5 - from which GpsGate used to copy the NMEA to COM6). COM3, COM4, COM5 all mean "the car's GPS":
// without the stock shell COM4; with it COM5, as the shell reads COM4 itself (rn2::CanMessageParser). Never COM3: the
// copies (VirtualSerial) open the real COM3 alone - VestaHome there would leave the navigators on COM4 / COM5 without
// data (and "Найти GPS" saved COM3 on the unit). Other ports - as chosen.
static bool NoShell()
{
    return !FindWindow(NULL, L"RadioCommWindow");
}

static bool GpsCanPort(const wchar_t* p)
{
    return !wcsncmp(p, L"COM3", 4) || !wcsncmp(p, L"COM4", 4) || !wcsncmp(p, L"COM5", 4);
}

static const wchar_t* GpsPortNow()
{
    if (!GpsCanPort(s_cfg.gpsPort))
        return s_cfg.gpsPort;
    return NoShell() ? L"COM4:" : L"COM5:";
}

static DWORD GpsBaud()
{
    if (s_cfg.gpsBaud)
        return s_cfg.gpsBaud;
    return GpsCanPort(s_cfg.gpsPort) && NoShell() ? 115200 : 0;
}

#ifndef UNDER_CE
static GpsSourceFn DemoGpsSource();   // (vh_demo.inc) the PC: the demo drive, NULL - gps.port's .nmea recording
#endif

static void GpsStartCore()
{
    InitializeCriticalSection(&s_gpsCs);
    GpsConfig c;
    memset(&c, 0, sizeof(c));
    c.notify = s_wnd;
    c.msg = WM_APP_GPS;
    c.port = GpsPortNow();
    c.baud = GpsBaud();
    c.app = L"VestaHome";
    c.log = GpsLogLine;
    c.exeDir = s_dir;
    c.onLine = GpsTapLine;
    c.onRaw = GpsTapRaw;
#ifndef UNDER_CE
    c.source = DemoGpsSource();
#endif
    GpsStart(&c);
}

static void GpsReopen()
{
    GpsConfigure(GpsPortNow(), GpsBaud());
}

static void GpsStopThread()
{
    GpsStop();
    if (s_canLog != INVALID_HANDLE_VALUE)
        CanLogToggle();   // close the record
}

// One line for the settings and the speed widget: what the port gives.
// brief: a short form for a row with a control on the right (no port name, no coordinates).
static void GpsStatusText(wchar_t* s, int n, bool brief)
{
    Gps g;
    GpsGet(&g);
    if (g.status == GPS_BUSY)
        _snwprintf(s, n, brief ? L"занят" : L"%s занят", g.port);
    else if (g.status != GPS_OPEN)
        _snwprintf(s, n, brief ? L"не открывается" : L"%s не открывается", g.port[0] ? g.port : GpsPortNow());
    else if (!g.lines || GetTickCount() - g.dataTick > 10000)
        wcsncpy(s, brief ? L"нет NMEA" : L"нет NMEA: выдачу включает навигация", n);
    else if (!GpsFresh(g, 5000))
        // ("нет фикса" was not understood - the user 2026-11-20: what it means for the clock)
        _snwprintf(s, n, brief ? L"время по GPS недоступно · %d спутн." : L"время по GPS недоступно · спутников %d",
                   g.sats);
    else if (brief)
        _snwprintf(s, n, L"фикс · спутников %d", g.sats);
    else
        _snwprintf(s, n, L"фикс · спутников %d · %.5f, %.5f", g.sats, g.lat, g.lon);
    s[n - 1] = 0;
    if (!g.owner && g.ownerApp[0]) {   // the port is read by another program (VestaCore shared memory)
        int l = (int)wcslen(s);
        _snwprintf(s + l, n - l, L" · через %s", g.ownerApp);
        s[n - 1] = 0;
    }
}

// The port and its speed on the "General" settings: arrows step through COM1..COM9 and kGpsBauds (as in
// YaMapsCE / OSMapsCE); every step is saved and the port reopened. A port that is not COMn (the PC's
// track.nmea) is shown as it is until an arrow is pressed.
static const DWORD kGpsBauds[] = { 0, 4800, 9600, 19200, 38400, 57600, 115200 };   // 0 = leave as is
enum { kGpsBaudCount = sizeof(kGpsBauds) / sizeof(kGpsBauds[0]) };

static int GpsPortNum()
{
    const wchar_t* p = s_cfg.gpsPort;
    return !_wcsnicmp(p, L"COM", 3) && p[3] >= L'1' && p[3] <= L'9' ? p[3] - L'0' : 0;
}

static void GpsPortText(wchar_t* s, int n)
{
    int k = GpsPortNum();
    if (GpsCanPort(s_cfg.gpsPort))   // the car's GPS: the port actually read
        _snwprintf(s, n, L"%.4s · машина", GpsPortNow());
    else if (k)
        _snwprintf(s, n, L"COM%d", k);
    else
        wcsncpy(s, s_cfg.gpsPort, n);
    s[n - 1] = 0;
}

static void GpsBaudText(wchar_t* s, int n)
{
    if (s_cfg.gpsBaud)
        _snwprintf(s, n, L"%u", (unsigned)s_cfg.gpsBaud);
    else
        wcsncpy(s, L"не менять", n);
    s[n - 1] = 0;
}

static void GpsPortStep(int dir)
{
    int k = GpsPortNum();
    if (k >= 3 && k <= 5)   // COM3..COM5 are one stop: "the car's GPS" (saved as COM4)
        k = dir > 0 ? 6 : 2;
    else {
        k = k ? k + dir : dir > 0 ? 1 : 9;
        k = k < 1 ? 9 : k > 9 ? 1 : k;
        if (k >= 3 && k <= 5)
            k = 4;
    }
    _snwprintf(s_cfg.gpsPort, 16, L"COM%d:", k);
    SaveCfg();
    GpsReopen();
}

static void GpsBaudStep(int dir)
{
    int i = 0;
    while (i < kGpsBaudCount && kGpsBauds[i] != s_cfg.gpsBaud)
        i++;
    i = i == kGpsBaudCount ? 0 : (i + dir + kGpsBaudCount) % kGpsBaudCount;
    s_cfg.gpsBaud = kGpsBauds[i];
    SaveCfg();
    GpsReopen();
}

// SYSTEMTIME moved by minutes (through FILETIME, 100 ns units).
static bool AddMinutes(SYSTEMTIME* t, int minutes)
{
    FILETIME ft;
    if (!SystemTimeToFileTime(t, &ft))
        return false;
    *(__int64*)&ft += (__int64)minutes * 600000000;
    return FileTimeToSystemTime(&ft, t) != 0;
}

// The clock from GPS (RMC is UTC): when it is off by more than 30 s (when and how often: GpsClockStep, clockfix.h).
// Set as local time = UTC + time.tz: the unit's own time zone comes back to the CE default (Pacific, UTC-8)
// with the registry on every boot, so SetSystemTime(UTC) showed 22:00 for 09:00 Moscow.
static GpsClock s_gpsClock;
// "Защита от ложного GPS" (s_cfg.gpsGuard; the user 2026-12-10: a jammed or false GPS made the clock jump, the date
// back to 2005): the clock right this start - the net, by hand, GPS found it right or set it (clockfix.h)
static bool    s_clockTrusted;
static __int64 s_clockSeen;      // the watch's mark: the clock (s, local) at s_clockSeenTick, right then
static DWORD   s_clockSeenTick;
static bool    s_clockHave;      // a mark with a real date (2020 on)

static bool McuSend6(const char* name, int a, int b, int c, int d, int e, int f);

static __int64 LocalSec(const SYSTEMTIME& t)   // s since 1601 (FILETIME / 1e7); 0 - not a time
{
    FILETIME ft;
    return SystemTimeToFileTime(&t, &ft) ? *(__int64*)&ft / 10000000 : 0;
}

static bool SecLocal(__int64 sec, SYSTEMTIME* t)
{
    __int64 v = sec * 10000000;
    return FileTimeToSystemTime((FILETIME*)&v, t) != 0;
}

static void ClockSeen(const SYSTEMTIME& t)
{
    s_clockSeen = LocalSec(t);
    s_clockSeenTick = GetTickCount();
    s_clockHave = t.wYear >= 2020;
}

// The clock kept not only in the MCU (the user 2026-12-10): time.saved in VestaHome.ini, the start raises the clock
// to it (ClockWatchTick). Written at each set and every 10 min (CfgSoon: the ini with what else changed).
static void ClockSave(const SYSTEMTIME& t)
{
    if (t.wYear < 2020)
        return;
    s_cfg.timeSaved = LocalSec(t);
    CfgSoon(5000);
}

// Sets the clock and gives it to the MCU too: at boot the unit's time comes from the MCU's clock, so a time set
// only with SetLocalTime was gone after a reboot (2026-10-17). As the stock shell does it (CSetupTimeDlg,
// Ghidra): SPApi_SetClockTime(hour, minute, second, year % 100, month, day) = MCU message 0x3C01.
static void ClockSet(const SYSTEMTIME& t)
{
    SetLocalTime(&t);
    McuSend6("SPApi_SetClockTime", t.wHour, t.wMinute, t.wSecond, t.wYear % 100, t.wMonth, t.wDay);
    ClockSeen(t);   // (ours: not a jump for the watch)
    ClockSave(t);
}

static void GpsTimeRefused(int how, const SYSTEMTIME& gt, __int64 d)   // the guard: logged once in 10 min
{
    static DWORD s_logged;
    if (how != GCLK_REFUSED || (s_logged && GetTickCount() - s_logged < 600000))
        return;
    s_logged = GetTickCount() | 1;
    VLog(L"часы: GPS даёт %02u.%02u.%04u %02u:%02u:%02u (сдвиг %+d мин) - не беру (защита от ложного GPS%s)", gt.wDay,
         gt.wMonth, gt.wYear, gt.wHour, gt.wMinute, gt.wSecond, (int)(d / 60),
         s_clockTrusted ? L", часы верны" : L", после запуска");
}

static void GpsTimeRight(int how, __int64 d)   // once a start (and after a zone change): the GPS found it right
{
    if (how == GCLK_FIRST)
        VLog(L"часы: по GPS верны (сдвиг %+d с)", (int)d);
}

static void GpsTimeSet(int how, const SYSTEMTIME& gt, const SYSTEMTIME& now, __int64 d)
{
    if (how != GCLK_SET)
        return;
    VLog(L"часы: по GPS %02u:%02u:%02u (UTC%+d мин), было %02u:%02u:%02u, сдвиг %+d с", gt.wHour, gt.wMinute,
         gt.wSecond, s_cfg.tzMin, now.wHour, now.wMinute, now.wSecond, (int)d);
    ClockSet(gt);
    VLog(L"часы: выставлены");
    _snwprintf(s_status, 96, L"время по GPS (было %+d с)", (int)-d);
}

static void GpsTimeSync(const Gps& g)   // (each fix; one not fresh does not run - GCLK_WAIT)
{
    SYSTEMTIME gt, now;
    __int64 d = 0;
    GetLocalTime(&now);
    s_gpsClock.guard = s_cfg.gpsGuard;
    s_gpsClock.trusted = s_clockTrusted;
    s_gpsClock.floorSec = s_cfg.timeSaved;
    int how = s_cfg.gpsTime ? GpsClockCheck(&s_gpsClock, g.date, g.time, s_cfg.tzMin, g.fixTick, now, &gt, &d)
                            : GCLK_WAIT;
    GpsTimeRight(how, d);
    GpsTimeRefused(how, gt, d);
    GpsTimeSet(how, gt, now, d);
    s_clockTrusted = s_gpsClock.trusted;
}

// The start: the clock before the time saved last (the MCU's clock reset - 2005, or behind) raised to it.
static void ClockStartRaise(const SYSTEMTIME& now)
{
    SYSTEMTIME t;
    if (!ClockBelowSaved(LocalSec(now), s_cfg.timeSaved) || !SecLocal(s_cfg.timeSaved, &t))
        return;
    VLog(L"часы: при запуске %02u.%02u.%04u %02u:%02u - раньше сохранённого, ставлю %02u.%02u.%04u %02u:%02u", now.wDay,
         now.wMonth, now.wYear, now.wHour, now.wMinute, t.wDay, t.wMonth, t.wYear, t.wHour, t.wMinute);
    ClockSet(t);
}

// The guard on, the clock right: set by another (Navitel's own GPS time, its FixupClock) more than 10 min off - put
// back where the ticks put it. Else the mark moves on, and time.saved every 10 min.
static bool ClockGoodTick(const SYSTEMTIME& now)
{
    __int64 expected = s_clockSeen + (__int64)(DWORD)(GetTickCount() - s_clockSeenTick) / 1000;
    SYSTEMTIME t;
    if (s_clockHave && s_cfg.gpsGuard && s_clockTrusted && ClockJumped(expected, LocalSec(now), kGuardStepSec) &&
        SecLocal(expected, &t)) {
        static DWORD s_logged;
        if (!s_logged || GetTickCount() - s_logged >= 60000) {
            s_logged = GetTickCount() | 1;
            VLog(L"часы: сдвинуты не VestaHome на %02u.%02u.%04u %02u:%02u - возвращаю %02u:%02u (защита от ложного GPS)",
                 now.wDay, now.wMonth, now.wYear, now.wHour, now.wMinute, t.wHour, t.wMinute);
        }
        ClockSet(t);
        return true;
    }
    ClockSeen(now);
    static DWORD s_savedTick;
    if ((!s_savedTick || GetTickCount() - s_savedTick >= 600000) && (!s_cfg.gpsGuard || s_clockTrusted)) {
        s_savedTick = GetTickCount() | 1;
        ClockSave(now);
    }
    return true;
}

// The clock watched (sheet 22: twice 2007-03-21 at the same time of day - 1024 weeks back, the GPS week's rollover,
// at a GPS fix; 05.11: Navitel each 10 s - its FixupClock with GPSEpoch 1, see NavitelEpoch): a year under 2020
// after a good one - put back (the MCU's too).
static void ClockWatchTick()   // once a second
{
    static bool s_started;
    SYSTEMTIME now;
    GetLocalTime(&now);
    if (!s_started) {
        s_started = true;
        ClockStartRaise(now);
        return;
    }
    if (now.wYear >= 2020 && ClockGoodTick(now))
        return;
    if (!s_clockHave)
        return;
    SYSTEMTIME t;
    FILETIME ft;
    __int64 guess = s_clockSeen * 10000000 + (__int64)(DWORD)(GetTickCount() - s_clockSeenTick) * 10000, back;
    // GPS week rollovers (1024 weeks, Navitel's GPSEpoch): the rolled time plus those is exact; the guess from the
    // tick drifted 1-6 s a time (05.11: 16 times in 3 min) - kept only when no rollover comes near it
    FILETIME nf;
    if (SystemTimeToFileTime(&now, &nf)) {
        static const __int64 kRollover = (__int64)1024 * 7 * 24 * 3600 * 10000000;
        back = *(__int64*)&nf;
        for (int k = 1; k <= 3; k++) {
            __int64 d = back + k * kRollover - guess;
            if (d > -(__int64)3600 * 10000000 && d < (__int64)3600 * 10000000)
                guess = back + k * kRollover;
        }
    }
    *(__int64*)&ft = guess;
    if (!FileTimeToSystemTime(&ft, &t))
        return;
    VLog(L"часы: откатились на %02u.%02u.%04u %02u:%02u:%02u - возвращаю %02u.%02u.%04u %02u:%02u:%02u", now.wDay,
         now.wMonth, now.wYear, now.wHour, now.wMinute, now.wSecond, t.wDay, t.wMonth, t.wYear, t.wHour, t.wMinute,
         t.wSecond);
    ClockSet(t);
}

// The date from the net (HU 2026-11-20: a car first fitted with the screenless unit - no GPS lines, the MCU's date
// 2005 after each engine off): while the clock has no real date, a server's Date once a minute (in its own thread; no
// net - nothing but a failed request); the UI thread sets it (WM_APP_NETTIME) with the zone, the MCU's too.
#define WM_APP_NETTIME (WM_APP + 34)
static SYSTEMTIME s_ntUtc;
static volatile LONG s_ntBusy;

static DWORD WINAPI NetTimeThread(LPVOID)
{
    char date[40] = "";
    HttpExtra x = { NULL, NULL, 0, date, sizeof(date) };
    unsigned char* body = NULL;
    int len = 0, status = 0;
    HttpGet("ya.ru", false, "/", &body, &len, &status, 0, 0, 0, &x);
    free(body);
    SYSTEMTIME t;
    if (HttpDate(date, &t) && t.wYear >= 2020) {
        s_ntUtc = t;
        PostMessage(s_wnd, WM_APP_NETTIME, 0, 0);
    }
    InterlockedExchange((LONG*)&s_ntBusy, 0);
    return 0;
}

// The net's date wanted: no real date, or the guard on and the clock not right yet this start (raised to time.saved:
// behind by the car's stop - the net's time taken however far, it is not the GPS).
static bool NetTimeWanted(const SYSTEMTIME& now)
{
    return now.wYear < 2020 || (s_cfg.gpsGuard && !s_clockTrusted);
}

static void NetTimeTick()   // once a second
{
    static DWORD s_ntTick;
    SYSTEMTIME now;
    GetLocalTime(&now);
    if (!s_cfg.gpsTime || !NetTimeWanted(now) || (s_ntTick && GetTickCount() - s_ntTick < 60000))
        return;
    s_ntTick = GetTickCount() | 1;
    if (InterlockedExchange((LONG*)&s_ntBusy, 1))
        return;
    HANDLE h = CreateThread(NULL, 0, NetTimeThread, NULL, 0, NULL);
    if (h)
        CloseHandle(h);
    else
        InterlockedExchange((LONG*)&s_ntBusy, 0);
}

static void NetTimeTake()   // WM_APP_NETTIME
{
    SYSTEMTIME t = s_ntUtc, now;
    GetLocalTime(&now);
    if (!NetTimeWanted(now) || !AddMinutes(&t, s_cfg.tzMin))   // (GPS was first)
        return;
    s_clockTrusted = true;
    VLog(L"часы: дата из сети %02u.%02u.%04u %02u:%02u:%02u (UTC%+d мин), было %02u.%02u.%04u %02u:%02u", t.wDay,
         t.wMonth, t.wYear, t.wHour, t.wMinute, t.wSecond, s_cfg.tzMin, now.wDay, now.wMonth, now.wYear, now.wHour,
         now.wMinute);
    ClockSet(t);
}

static int TzMinutes()
{
    return s_cfg.tzMin;
}

// The zone arrows: one hour a step, UTC-12 .. UTC+14. The clock moves with the zone right away (as a phone's
// does), and the next GPS fix sets it again with the new zone.
static void TzStep(int dir)
{
    int m = s_cfg.tzMin + dir * 60;
    if (m < -12 * 60 || m > 14 * 60)
        return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    if (AddMinutes(&t, m - s_cfg.tzMin))
        ClockSet(t);
    s_clockTrusted = true;   // (by hand)
    VLog(L"часовой пояс: %+d -> %+d мин", s_cfg.tzMin, m);
    s_cfg.tzMin = m;
    memset(&s_gpsClock, 0, sizeof(s_gpsClock));
    SaveCfg();
}

// The clock by hand ("General"): the arrows step the hour or the minute within the day, seconds to 0.
static void ClockStep(bool hour, int dir)
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    if (hour)
        t.wHour = (WORD)((t.wHour + dir + 24) % 24);
    else
        t.wMinute = (WORD)((t.wMinute + dir + 60) % 60);
    t.wSecond = 0;
    t.wMilliseconds = 0;
    s_clockTrusted = true;
    ClockSet(t);
    VLog(L"часы вручную: %02u:%02u", t.wHour, t.wMinute);
}

// The date by hand ("General", the user 2026-12-15: a unit without GPS and net showed 2 January after each start):
// arg = the field (DSTEP_*, clockfix.h) * 4 + (0 back, 2 on): a row's Stepper base field * 4 + 1, its arrows -1, +1.
static void DateStepBy(int arg)
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    DateStep(&t, arg / 4, arg % 4 ? 1 : -1, BuildYear(__DATE__));
    s_clockTrusted = true;
    ClockSet(t);
    VLog(L"дата вручную: %02u.%02u.%04u", t.wDay, t.wMonth, t.wYear);
}

// ---------------------------------------------------------------- Settings -> Network

// "Network" (the user 2026-10-30): the USB modem - its state and the button, the operator's preset (by the SIM,
// Russia's and the CIS's, own), its APN / login / password typed, dialing by itself
static int NetOwn()   // the "own" operator's number (after the presets)
{
    int n = 0;
    MdmOps(&n);
    return n + 1;
}

static void NetOpName(int op, wchar_t* s, int cap)
{
    int n = 0;
    const MdmOp* ops = MdmOps(&n);
    if (op <= 0)
        wcsncpy(s, L"Авто (по SIM)", cap);
    else if (op <= n)
        wcsncpy(s, ops[op - 1].name, cap);
    else
        wcsncpy(s, L"Свой", cap);
    s[cap - 1] = 0;
}

static void NetOpStep(int d)   // the operator stepped: its preset's APN, login, password (by the SIM: none)
{
    int n = 0;
    const MdmOp* ops = MdmOps(&n);
    s_cfg.netOp = (s_cfg.netOp + d + n + 2) % (n + 2);
    if (s_cfg.netOp >= 1 && s_cfg.netOp <= n) {
        const MdmOp& o = ops[s_cfg.netOp - 1];
        _snwprintf(s_cfg.netApn, 64, L"%S", o.apn);
        _snwprintf(s_cfg.netUser, 32, L"%S", o.user);
        _snwprintf(s_cfg.netPass, 32, L"%S", o.pass);
    } else if (!s_cfg.netOp)
        s_cfg.netApn[0] = s_cfg.netUser[0] = s_cfg.netPass[0] = 0;
    SaveCfg();
}

// The phone's internet over Bluetooth (the user 2026-10-31; Android: "Hotspot -> Bluetooth tethering"): the stack's
// PAN through our proxy (btshm.h BT_CMD_PAN) - the connected phone as its NAP; the network adapter BTCENDIS1 (the
// firmware's registry) gets its address from the phone by DHCP
static char s_panIp[16];   // BTCENDIS1's address while online
static char s_panGw[16];   // and its gateway - the phone ("" not told)

static bool NetPhoneThere(const BtState& bt)
{
    return bt.devAddr[0] && (bt.hf == 2 || bt.av >= 1);
}

static bool NetPhone(BtState* bt)   // a phone connected by Bluetooth (calls or music): its address in bt
{
    return BtGet(bt, NULL) && NetPhoneThere(*bt);
}

// connects the phone left unanswered in a row (HU 2026-11-05: then every later one too, till paired anew - its
// "Bluetooth-модем" off): after two no more by itself, the hint instead; a tap tries again
static int   s_panMiss;
// the BT modem's stack stuck (netmode.h PanStuck): connects left unanswered 20 s and refusals after them, this boot
// (the stack keeps it over the phone's comings and goings and Bluetooth's off / on)
static int   s_panNoAnswer, s_panRefused;
// ... and the user's taps on it then (PanStuckHint): one waiting for its answer, those refused
static bool  s_panTapStuck;
static int   s_panTapRefused;
// ... and its rescue (netmode.h PanRescueStep): the link to the phone dropped, the phone and the BT modem again
static PanRescue s_panRescue;          // (zero: PRS_IDLE)
static bool      s_panUnanswered;      // PanAuto: a connect left unanswered 20 s this second
static wchar_t   s_panRescueAddr[20];  // the phone whose link was dropped

// The cure for the stack's hang (VestaPan/native/panfix.h): a kernel driver that takes the never answered message out of
// the PAN's start. Loaded before the first connect of a boot (once the stack hangs no driver loads any more); it stays
// till the reboot, told by its event (VestaHome started again finds it; the registry outlives a reboot by command).
enum { VPF_NONE, VPF_ON, VPF_NO_STACK, VPF_OTHER_BUILD };   // VestaPan's Result (vpan.cpp)
static int s_panFix;   // VPF_*

static bool PanStuckNow()
{
    return PanStuck(s_panFix == VPF_ON, s_panNoAnswer, s_panRefused);
}

#ifdef UNDER_CE
#define VPAN_ON_EVENT L"VestaPanOn"   // (panfix.h)

static bool PanFixOn()
{
    HANDLE e = OpenEvent(EVENT_ALL_ACCESS, FALSE, VPAN_ON_EVENT);
    if (e)
        CloseHandle(e);
    return e != NULL;
}

static int PanFixResult(HKEY k)
{
    DWORD v, type, size = sizeof(v);
    return RegQueryValueEx(k, L"Result", NULL, &type, (BYTE*)&v, &size) == ERROR_SUCCESS && type == REG_DWORD ? (int)v
                                                                                                             : VPF_NONE;
}
#endif

static void PanFixLoad()   // (no stack yet: again at the next connect)
{
#ifdef UNDER_CE
    if (s_panFix == VPF_ON || s_panFix == VPF_OTHER_BUILD)
        return;
    HKEY k;
    DWORD disp;
    if (RegCreateKeyEx(HKEY_LOCAL_MACHINE, L"Drivers\\VestaPan", 0, NULL, 0, 0, NULL, &k, &disp) != ERROR_SUCCESS)
        return;
    if (PanFixOn()) {
        s_panFix = VPF_ON;
    } else {
        RegDw(k, L"Result", VPF_NONE);
        wchar_t src[MAX_PATH];
        _snwprintf(src, MAX_PATH, L"%sVestaPan.dll", s_dir);
        BOOL copied = CopyFile(src, L"\\Windows\\VestaPan.dll", FALSE);
        DWORD err = copied ? 0 : GetLastError();
        if (copied) {
            RegStr(k, L"Dll", L"VestaPan.dll");
            RegStr(k, L"Prefix", L"VPF");
            if (!ActivateDeviceEx(L"Drivers\\VestaPan", NULL, 0, NULL))
                err = GetLastError();
            s_panFix = PanFixResult(k);
        }
        static const wchar_t* const kWhat[] = { L"не загрузилась", L"включена", L"стека Bluetooth ещё нет",
                                                L"другая прошивка, не включена" };
        VLog(L"BT-модем: защита от зависания - %s (%lu)", kWhat[s_panFix >= 0 && s_panFix < 4 ? s_panFix : 0], err);
    }
    RegCloseKey(k);
#endif
}

static bool  s_netPanAsked;   // the BT modem's off asked since the mode turned (NetModeTick)
// Wireless Android Auto's own network (vh_plugins.inc ApAaAll): the radio is the access point's, the internet the BT
// modem's while its session runs (apaa.h ApAaPan); the settings' mode waits
static bool  s_netAa, s_netAaLink, s_netAaMiss;
static DWORD s_netAaTick;

static void NetPanLabel(const BtState& bt, bool phone, wchar_t* s, int cap)   // (40 characters at most: the button)
{
    if (s_cfg.netMode != NM_PAN && !s_netAa)
        wcsncpy(s, L"выключен: выбран интернет через Wi-Fi", cap);
    else if (s_panRescue.stage == PRS_DROPPED)
        wcsncpy(s, L"нет ответа: переподключаю телефон…", cap);
    else if (!phone)
        wcsncpy(s, L"телефон не подключён по Bluetooth", cap);
    else if (bt.pan != BT_PAN_ONLINE && PanStuckNow())   // (by steps: netmode.h PanStuckHint)
        wcsncpy(s, PanStuckHint(true, s_panTapRefused) == PSH_REBOOT ? L"всё равно отказ: перезагрузите ГУ"
                                                                     : L"на телефоне включите «Bluetooth-модем»", cap);
    else if (bt.pan == BT_PAN_ONLINE && s_panIp[0])
        _snwprintf(s, cap, L"в сети · %S", s_panIp);
    else if (bt.pan == BT_PAN_ONLINE)
        wcsncpy(s, L"подключено, ждём адрес…", cap);
    else if (bt.pan == BT_PAN_CONNECTING)
        wcsncpy(s, L"подключение…", cap);
    else if (s_panMiss >= 2)
        wcsncpy(s, L"нет ответа: включите «Bluetooth-модем»", cap);
    else if (bt.pan == BT_PAN_FAILED)
        wcsncpy(s, L"не вышло: включён ли «Bluetooth-модем»?", cap);
    else
        wcsncpy(s, L"на телефоне включите «Bluetooth-модем»", cap);
    s[cap - 1] = 0;
}

// HU 2026-10-31: connected only by hand; under load (traffic, internet radio) the link stood still with no event -
// off and on again brought it back in 0.2 s. So: by itself (Автоподключение) 10 s after the phone is there, no other
// internet, not in a call, not after the user's "Отключить" (till the phone goes); "подключение" at most 20 s; while
// online a check every minute (the phone's ping, else a TCP handshake) - two failed: off, and on again in 3 s; Wi-Fi hands no networks meanwhile.
static bool  s_panHeld;               // switched off by hand
static DWORD s_panPhone, s_panNext, s_panWait = 60000, s_panConn, s_panCheck;
static volatile LONG s_panProbe;      // the check: 0 running / none, 2 the phone answered, 1 the internet, -1 failed
static LONG s_panWay;                 // the last good one's way (2 / 1: logged when it changes)
static PanHealth s_panHealth;

static void NetAaSet(bool on, bool link)   // (VestaAuto says the same again every 30 s: nothing changed then)
{
    if (on == s_netAa && link == s_netAaLink)
        return;
    if (link && !s_netAaLink)
        s_netAaTick = GetTickCount();
    if (!on || !s_netAa)
        s_netAaMiss = false;
    s_netAa = on;
    s_netAaLink = link;
    s_netPanAsked = false;
    s_panNext = GetTickCount() + 10000;   // (over: the settings' BT modem not at once after its off)
}

static bool PlugRunning(const wchar_t* id);   // (vh_plugins.inc: the add-on connected)

static void PanSend(const BtState& bt, bool on)
{
    wchar_t a[20];
    MultiByteToWideChar(CP_ACP, 0, bt.devAddr, -1, a, 20);
    a[19] = 0;
    // (HU 2026-11-17: the PAN stuck for an hour - the phone's links and Android Auto beside each try, to tell why)
    VLog(L"BT-модем: %s %s (телефон: A2DP %d, HFP %d, AVRCP %d, звонок %d; Android Auto %s)", on ? L"подключить" : L"отключить",
         a, bt.av, bt.hf, bt.avrcp, bt.call[0], PlugRunning(L"VestaAuto") ? L"запущено" : L"нет");
    if (on)
        PanFixLoad();
    BtCmdText(BT_CMD_PAN, on ? a : L"");
    s_panConn = on ? GetTickCount() : 0;
}

static void NetPanTap()
{
    BtState bt;
    if (!NetPhone(&bt))
        return;
    bool on = bt.pan == BT_PAN_ONLINE || bt.pan == BT_PAN_CONNECTING;
    s_panHeld = on;
    s_panWait = 60000;
    s_panMiss = 0;
    s_panTapStuck = !on && PanStuckNow();
    PanSend(bt, !on);
}

// HU 2026-11-06: the old check resolved "ya.ru" and lied - a name answers from the cache while no byte goes
// through (28 min "online" with no data). Now a TCP handshake to a number, no resolver in the way: the phone's
// internet works if the SYN gets an ACK. Two places: an operator or a VPN may close one port, and a false "dead" means
// taking the link down for nothing.
#define PAN_PROBE_SEC  8   // (was 4: on the move one lost SYN - CE sends it again after 3 s - made a false miss)

static bool PanReach(const char* ip, int port)   // a TCP handshake to a number, PAN_PROBE_SEC at most
{
    bool ok = false;
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s != INVALID_SOCKET) {
        sockaddr_in sa;
        memset(&sa, 0, sizeof(sa));
        sa.sin_family = AF_INET;
        sa.sin_port = htons((u_short)port);
        sa.sin_addr.s_addr = inet_addr(ip);
        u_long nb = 1;
        ioctlsocket(s, FIONBIO, &nb);
        if (connect(s, (sockaddr*)&sa, sizeof(sa)) == 0) {
            ok = true;   // connected at once
        } else if (WSAGetLastError() == WSAEWOULDBLOCK) {
            fd_set set, err;
            FD_ZERO(&set);
            FD_ZERO(&err);
            FD_SET(s, &set);
            FD_SET(s, &err);
            timeval tv;
            tv.tv_sec = PAN_PROBE_SEC;
            tv.tv_usec = 0;
            if (select(0, NULL, &set, &err, &tv) > 0 && FD_ISSET(s, &set)) {
                int so = 0, len = sizeof(so);   // writable also when refused: the real answer is the error
                if (getsockopt(s, SOL_SOCKET, SO_ERROR, (char*)&so, &len) == 0 && so == 0)
                    ok = true;
            }
        }
        closesocket(s);
    }
    return ok;
}

// A name's address (the resolver's cache may answer it with no net: the handshake after it is the check), then a TCP
// handshake to it.
static bool PanReachName(const char* host, int port)
{
    hostent* he = gethostbyname(host);
    if (!he || he->h_addrtype != AF_INET || !he->h_addr_list[0])
        return false;
    in_addr a;
    memcpy(&a, he->h_addr_list[0], sizeof(a));
    return PanReach(inet_ntoa(a), port);
}

// The phone itself (the user 2026-12-15): off / on again mends only the Bluetooth link, not the phone's own internet
// (no coverage, jammers) - so the phone answering the ping means the link is up, whatever the internet does. An echo
// to the gateway, twice, 2 s each; iphlpapi.dll's Icmp* at run time (only COREDLL and WS2 imported).
static bool PanPing(const char* ip)
{
#ifdef UNDER_CE
    typedef HANDLE (WINAPI* IcmpOpenFn)(void);
    typedef DWORD (WINAPI* IcmpEchoFn)(HANDLE, IPAddr, LPVOID, WORD, PIP_OPTION_INFORMATION, LPVOID, DWORD, DWORD);
    typedef BOOL (WINAPI* IcmpCloseFn)(HANDLE);
    static IcmpOpenFn open;
    static IcmpEchoFn echo;
    static IcmpCloseFn close;
    if (!open) {
        HMODULE m = LoadLibrary(L"iphlpapi.dll");
        if (!m)
            return false;
        echo = (IcmpEchoFn)GetProcAddress(m, L"IcmpSendEcho");
        close = (IcmpCloseFn)GetProcAddress(m, L"IcmpCloseHandle");
        open = echo && close ? (IcmpOpenFn)GetProcAddress(m, L"IcmpCreateFile") : NULL;
    }
    IPAddr to = inet_addr(ip);
    if (!open || !ip[0] || to == INADDR_NONE)
        return false;
    HANDLE h = open();
    if (h == INVALID_HANDLE_VALUE)
        return false;
    char data[32] = "VestaHome";
    BYTE reply[sizeof(ICMP_ECHO_REPLY) + sizeof(data) + 8];
    bool ok = false;
    for (int i = 0; i < 2 && !ok; i++)
        ok = echo(h, to, data, sizeof(data), NULL, reply, sizeof(reply), 2000) > 0
             && ((ICMP_ECHO_REPLY*)reply)->Status == IP_SUCCESS && ((ICMP_ECHO_REPLY*)reply)->Address == to;
    close(h);
    return ok;
#else
    (void)ip;
    return false;
#endif
}

// When the phone does not answer the ping (some ignore it, or no gateway told): the link through the phone - any one
// answer is enough (it is the BT link and the phone's net that are checked, not a site). First the MAX messenger's server (the user 2026-12-15: the mobile net is jammed at times - the network
// there, the internet not, but MAX is let through: it is on the white lists), then Yandex's DNS, then Cisco's OpenDNS
// on 443 (the user 2026-11-06: 1.1.1.1 is blocked in Russia).
static DWORD WINAPI PanProbeThread(LPVOID)
{
    char gw[16];
    memcpy(gw, s_panGw, sizeof(gw));
    gw[15] = 0;
    s_panProbe = PanPing(gw) ? 2 : PanReachName("api.oneme.ru", 443) || PanReach("77.88.8.8", 53) || PanReach("208.67.222.222", 443)
                 ? 1 : -1;
    return 0;
}

static void PanCheck(const BtState& bt)   // online: the check every minute; failed ones - off, on again in 3 s (panhealth.h)
{
    DWORD now = GetTickCount();
    if (s_panProbe) {
        bool ok = s_panProbe > 0, was = s_panHealth.fails > 0 || s_panHealth.misses > 0;
        int n = s_panHealth.fails + 1;
        bool again = PanHealthStep(&s_panHealth, ok);
        if (!ok)
            VLog(L"BT-модем: нет связи (%d)%s", n, again ? L" - выключаю и включаю" : L"");
        else if (was || s_panProbe != s_panWay)
            VLog(s_panProbe == 2 ? L"BT-модем: связь есть (телефон отвечает)"
                                 : L"BT-модем: связь есть (телефон не отвечает на ping, интернет через него есть)");
        if (ok)
            s_panWay = s_panProbe;
        s_panProbe = 0;
        if (again) {
            PanSend(bt, false);
            s_panNext = now + 3000;
            s_panWait = 60000;
            return;
        }
    }
    if (now - s_panCheck < 60000)
        return;
    s_panCheck = now;
    HANDLE h = CreateThread(NULL, 0, PanProbeThread, NULL, 0, NULL);
    if (h)
        CloseHandle(h);
}

static bool NetOther()   // another internet: Wi-Fi with its address (not a 169.254: HU 2026-11-29) or the USB modem
{
    WifiInfo w;
    WifiGet(&w);
    ModemInfo m;
    ModemGet(&m);
    return (w.state == WIFI_CONNECTED && IpUsable(w.ip)) || m.online;
}

static bool WifiIsAp()   // the unit's Wi-Fi is the access point (for Android Auto or by hand): no internet through it
{
    WifiInfo w;
    WifiGet(&w);
    return w.state == WIFI_AP;
}

static void PanAuto(const BtState& bt)   // every second while a phone is connected
{
    DWORD now = GetTickCount();
    if (!s_panPhone)
        s_panPhone = now | 1;
    if (bt.pan == BT_PAN_CONNECTING && s_panConn && now - s_panConn > 20000) {   // no answer: let it go
        s_panMiss++;
        s_panNoAnswer++;
        s_panUnanswered = true;
        s_netAaMiss = true;
        PanSend(bt, false);
        s_panNext = now + s_panWait;
        return;
    }
    if (bt.pan == BT_PAN_ONLINE) {
        s_panWait = 60000;
        s_panMiss = 0;
        if (!s_cfg.panSeen) {   // (apaa.h: Android Auto may ask for it)
            s_cfg.panSeen = true;
            SaveCfg();
        }
        s_panNext = now + 10000;   // dropped by the phone: not again at once (HU 05.11: 0.27 s after - no answer)
        PanCheck(bt);
        return;
    }
    if (s_netAa)
        return;   // (NetAaTick)
    // (not before the phone's music link is up - the user 2026-11-25: VestaLogs(6), the first try with A2DP and AVRCP
    // still coming up went unanswered 20 s, then two refusals and no more tries); only in the BT modem's mode, the
    // Wi-Fi's radio off (netmode.h); its stack stuck - no use (a reboot only)
    WifiInfo w;
    WifiGet(&w);
    if (!s_cfg.netAuto || s_panHeld || s_panMiss >= 2 || PanStuckNow() ||
        s_panRescue.stage == PRS_DROPPED ||
        !PanModeAllows(s_cfg.netMode, s_cfg.btOwner, w.state, WifiHung()) || bt.pan == BT_PAN_CONNECTING ||
        bt.av < 1 || bt.call[0] != BT_CALL_NONE ||
        now - s_panPhone < 10000 || (LONG)(now - s_panNext) < 0 || NetOther())
        return;
    s_panNext = now + s_panWait;
    s_panWait = s_panWait < 150000 ? s_panWait * 2 : 300000;
    PanSend(bt, true);
}

// ---- One internet over the air (netmode.h; the user 2026-12-03): the Wi-Fi or the BT modem (Settings -> Network).
// The mode turned: the other one let go first - the BT modem off, then the Wi-Fi's radio on; or the Wi-Fi's radio off,
// then the BT modem by itself (PanAuto). Bluetooth's owner goes with it (the BT modem is the phone's).
static bool  s_netWifiBack;   // the mode turned to the Wi-Fi: its radio to come on (NetModeTick)
static DWORD s_netSwitchTick;
static void BtOwnerSet(int owner);                 // (vh_resume.inc)
static void BtPhoneBack(const wchar_t* why);

// The internet's mode alone (BtOwnerSet's part); NetModeSet - with Bluetooth made whole (netmode.h BtUseSettle)
static bool NetModeApply(int mode, const wchar_t* why)
{
    if (mode == s_cfg.netMode)
        return false;
    s_cfg.netMode = mode;
    s_netWifiBack = mode == NM_WIFI;
    s_netPanAsked = false;
    s_netSwitchTick = GetTickCount();
    SaveCfg();
    VLog(L"сеть: интернет - %s (%s)", mode == NM_PAN ? L"BT-модем, Wi-Fi выключаю" : L"Wi-Fi, BT-модем отключаю", why);
    return true;
}

static void NetModeSet(int mode, const wchar_t* why)
{
    if (NetModeApply(mode, why) && (BtUseSettle(BU_NET, mode, s_cfg.btOwner, s_cfg.obdWifi) & BUA_PHONE))
        BtPhoneBack(L"интернет через BT-модем - Bluetooth телефону");
}

static void NetWifiSet(bool on)   // the Wi-Fi's switch with its radio, for the mode
{
    s_cfg.wifiOn = s_on[T_WIFI] = on;
    SaveCfg();
    WifiEnable(on);
}

static void NetAaTick(const BtState& bt, bool panUp)   // NetModeTick while the network is Android Auto's
{
    if (bt.call[0] != BT_CALL_NONE)
        return;
    ApAaPanIn in = { s_netAaLink, panUp, s_cfg.panSeen, s_netAaMiss || PanStuckNow(),
                     GetTickCount() - s_netAaTick };
    int act = ApAaPan(in);
    if (act == APAN_OFF && !s_netPanAsked) {
        VLog(L"сеть: Android Auto по Wi-Fi - BT-модем отпускаю, пока телефон входит в точку ГУ");
        s_netPanAsked = true;
        PanSend(bt, false);
    } else if (act == APAN_ON && NetPhoneThere(bt) && (LONG)(GetTickCount() - s_panNext) >= 0) {
        VLog(L"сеть: Android Auto по Wi-Fi идёт - интернет через BT-модем");
        s_panNext = GetTickCount() + 60000;
        PanSend(bt, true);
    }
}

static void NetModeTick()   // every second
{
    BtState bt;
    bool proxy = BtGet(&bt, NULL);
    if (s_netAa) {
        if (proxy)
            NetAaTick(bt, bt.pan == BT_PAN_CONNECTING || bt.pan == BT_PAN_ONLINE);
        return;
    }
    NetModeIn in;
    in.mode = s_cfg.netMode;
    in.wifiOn = s_cfg.wifiOn;
    in.wifiBack = s_netWifiBack;
    in.panUp = proxy && (bt.pan == BT_PAN_CONNECTING || bt.pan == BT_PAN_ONLINE);
    in.panAsked = s_netPanAsked;
    in.sinceSwitch = GetTickCount() - s_netSwitchTick;
    int act = NetModeStep(in);
    if (act & NMA_WIFI_OFF) {
        VLog(L"сеть: режим BT-модема - радио Wi-Fi выключаю");
        NetWifiSet(false);
    }
    if (act & NMA_PAN_OFF) {
        VLog(L"сеть: режим Wi-Fi - BT-модем отключаю");
        PanSend(bt, false);
        s_netPanAsked = true;
    }
    if (act & NMA_WIFI_ON) {
        VLog(L"сеть: режим Wi-Fi - радио Wi-Fi включаю%s", in.panUp ? L" (BT-модем ещё не отключился)" : L"");
        s_netWifiBack = false;
        NetWifiSet(true);
    }
}

// Every second: the BT modem's rescue (netmode.h PanRescueStep) - the drop not in a call, the phone connected again if
// the stack does not, the BT modem once more; refused at once after it - stuck (PanStuck)
static void PanRescueTick(const BtState& bt, bool refused)
{
    PanRescueIn in;
    in.now = GetTickCount();
    in.unanswered = s_panUnanswered && s_panFix != VPF_ON;   // (cured: nothing to free)
    s_panUnanswered = false;
    in.refused = refused;
    in.online = bt.pan == BT_PAN_ONLINE;
    in.call = bt.call[0] != BT_CALL_NONE || bt.call[1] != BT_CALL_NONE || bt.hfAudio == 1;
    in.phone = bt.hf == 2;
    in.want = s_cfg.netMode == NM_PAN && !s_panHeld && !s_netAa;
    switch (PanRescueStep(&s_panRescue, in)) {
    case PRA_DROP:
        VLog(L"BT-модем: телефон не ответил - разрываю связь и подключаю заново");
        MultiByteToWideChar(CP_ACP, 0, bt.devAddr, -1, s_panRescueAddr, 20);
        s_panRescueAddr[19] = 0;
        s_panNoAnswer = s_panRefused = 0;   // (the drop frees the stack's PAN: not stuck unless the retry says so)
        BtCmd(BT_CMD_LINKDROP);
        break;
    case PRA_CONNECT:
        VLog(L"BT-модем: телефон не вернулся сам - подключаю");
        BtCmdText(BT_CMD_CONNECT, s_panRescueAddr[0] ? s_panRescueAddr : s_cfg.btLast);
        break;
    case PRA_PAN:
        VLog(L"BT-модем: телефон снова подключён - запрашиваю BT-модем ещё раз");
        s_panNext = in.now + s_panWait;   // (PanAuto not at the same time)
        PanSend(bt, true);
        break;
    case PRA_STUCK:
        VLog(L"BT-модем: и после разрыва связи стек отказывает сразу - поможет только перезагрузка ГУ");
        s_panNoAnswer = s_panRefused = 1;   // PanStuck: no more tries this boot
        break;
    }
}

// Every second: the state's changes logged; online - the adapter's address, asked till it has one
static void NetPanWatch()
{
    static int s_last = -1;
    static DWORD s_lastTick;
    BtState bt;
    if (!BtGet(&bt, NULL))
        return;
    bool refused = bt.pan == BT_PAN_FAILED && (bt.pan != s_last || bt.panTick != s_lastTick);
    if (bt.pan != s_last || refused) {   // (each refusal: they come
        static const wchar_t* kNames[4] = { L"нет", L"подключение", L"в сети", L"не вышло" };     //  one after another)
        VLog(L"BT-модем: %s", bt.pan >= 0 && bt.pan < 4 ? kNames[bt.pan] : L"?");
        if (refused && s_panTapStuck) {
            s_panTapStuck = false;
            s_panTapRefused++;
        }
        if (bt.pan == BT_PAN_FAILED && s_panFix != VPF_ON && s_panNoAnswer && !s_panRefused++)
            VLog(L"BT-модем: после подключения без ответа стек Bluetooth отказывает сразу - поможет только "
                 L"перезагрузка ГУ (выкл./вкл. Bluetooth не помогает)");
        s_last = bt.pan;
        s_lastTick = bt.panTick;
        s_panIp[0] = s_panGw[0] = 0;
        s_panWay = 0;
        if (bt.pan == BT_PAN_ONLINE) {   // the route comes up after "в сети": the first check a minute later (HU
            s_panCheck = GetTickCount(); //  2026-11-29: 1 s after - a false "нет связи (1)"), the old misses gone
            s_panHealth.fails = 0;   // (the misses kept: did the off / on help - panhealth.h)
        }
    }
    if (bt.pan == BT_PAN_ONLINE && !s_panIp[0]) {
        AdapterIp("BTCENDIS1", s_panIp, s_panGw);
        if (s_panIp[0])
            VLog(L"BT-модем: адрес %S, телефон %S", s_panIp, s_panGw[0] ? s_panGw : "?");
    }
    WifiQuiet(bt.pan == BT_PAN_ONLINE);
    if (NetPhone(&bt)) {
        PanAuto(bt);
    } else {   // the phone gone: by itself again next time
        s_panPhone = 0;
        s_panHeld = false;
        s_panMiss = 0;
        s_panWait = 60000;   // (HU 2026-11-30: the waits doubled over three phone returns, after OBD the next try was 5 min off)
    }
    PanRescueTick(bt, refused);
}

static void ScrSetNet(HDC dc)
{
    Settings(dc, S_SET_NET);
    wchar_t st[64], op[40];
    ModemLabel(st, 64);   // (the diagnostics' button's text: its "USB-модем:" and "· подключить" off for the row)
    wchar_t* c = wcsstr(st, L": ");
    if (c)
        memmove(st, c + 2, (wcslen(c + 2) + 1) * sizeof(wchar_t));
    c = wcsrchr(st, L'·');
    if (c && (wcsstr(c, L"подключить") || wcsstr(c, L"отключить") || wcsstr(c, L"ещё раз")))
        c[c > st ? -1 : 0] = 0;
    ModemInfo m;
    ModemGet(&m);
    // (the order: the user 2026-11-16; "Интернет" first - one over the air, the user 2026-12-03: 7 rows, scrolled)
    int y = SetScrollBegin(dc, 7);
    static const wchar_t* const kNet[2] = { L"Wi-Fi", L"BT-модем" };
    s_seg[G_NETMODE] = s_cfg.netMode;
    SetRowS(dc, y, L"Интернет", L"одно из двух");
    Seg(dc, 472, y + 6 + kSetPad, 240, 44, kNet, 2, G_NETMODE, 15);
    SetRowS(dc, y += kSetHS, L"USB-модем", st);
    Button(dc, 552, y + 6 + kSetPad, 160, 44, s_rasBusy ? L"…" : m.online ? L"Отключить" : L"Подключить",
           m.online ? B_SEL : B_N, IC_NONE, 16, 0, s_rasBusy ? A_NONE : A_MODEMTEST);
    NetOpName(s_cfg.netOp, op, 40);
    SetRowS(dc, y += kSetHS, L"3G-модем: оператор, APN", op);
    Button(dc, 552, y + 6 + kSetPad, 160, 44, L"Настроить", B_N, IC_NONE, 16, 0, A_SCREEN, S_SET_NET3G);
    BtState bt;
    bool phone = NetPhone(&bt);
    bool may = phone && s_cfg.netMode == NM_PAN;   // (the Wi-Fi's mode: the BT modem off - the row tells why)
    wchar_t pan[80];
    NetPanLabel(bt, phone, pan, 80);
    SetRowS(dc, y += kSetHS, L"BT-модем (телефон)", pan);
    bool panOn = phone && (bt.pan == BT_PAN_ONLINE || bt.pan == BT_PAN_CONNECTING);
    Button(dc, 552, y + 6 + kSetPad, 160, 44, panOn ? L"Отключить" : L"Подключить", !may ? B_DIS : panOn ? B_SEL : B_N,
           IC_NONE, 16, 0, may ? A_NETPAN : A_NONE);
    SetRowS(dc, y += kSetHS, L"Автоподключение", L"при вставке модема и после обрыва");
    Toggle(dc, 640, y + 10 + kSetPad, T_NET_AUTO);
    SetRowS(dc, y += kSetHS, L"Телефон по USB", L"Android Auto и USB-модем телефона по кабелю");
    Toggle(dc, 640, y + 10 + kSetPad, T_PHONE_USB);
    SetRowS(dc, y += kSetHS, L"Режим совместимости", L"телефон по USB любой марки (если свой не находится)", true);
    Toggle(dc, 640, y + 10 + kSetPad, T_PHONE_ANY);
    SetScrollEnd(dc);
}

// The 3G modem's operator, APN, login (the user 2026-11-15: on their own screen, by a button - room on "Сеть")
static void ScrSetNet3G(HDC dc)
{
    Settings(dc, S_SET_NET3G);
    wchar_t op[40];
    SetRow(dc, 64, L"Оператор модема");
    NetOpName(s_cfg.netOp, op, 40);
    Stepper(dc, 480, 68, 280, op, 48, 15, A_NETOP);
    bool sim = s_cfg.netOp == 0;
    SetRow(dc, 120, L"APN", sim ? L"по SIM-карте (нажмите, чтобы задать)" : s_cfg.netApn[0] ? s_cfg.netApn : L"—",
           false, A_KEYS, K_NETAPN);
    SetRow(dc, 176, L"Логин и пароль", L"для оператора «Свой»");   // (two keyboards: the login, the password)
    Button(dc, 480, 182, 136, 44, s_cfg.netUser[0] ? s_cfg.netUser : L"Логин", B_N, IC_NONE, 15, 0, A_KEYS,
           K_NETUSER);
    Button(dc, 624, 182, 136, 44, s_cfg.netPass[0] ? L"••••" : L"Пароль", B_N, IC_NONE, 15, 0, A_KEYS, K_NETPASS);
}


// Dialing by itself (Settings -> Network: on by default): the driver registered at the start; the modem in, a SIM,
// not online - dial, again after a failure in 30 s, then doubling up to 5 minutes; hung up by hand - not till the
// modem is out and in again
static void NetAutoStep()   // every second
{
    NetModeTick();
    NetPanWatch();
#ifdef UNDER_CE
    static DWORD s_next, s_wait = 30000;
    if ((!s_cfg.netAuto && !s_netWait) || s_modemState < 0 || s_rasBusy)
        return;
    if (!s_modemState) {
        ModemUsbSet();
        return;
    }
    ModemInfo m;
    ModemGet(&m);
    if (!m.port[0] || m.online) {   // out (the next one in dials), or online
        s_netHeld = s_netHeld && m.port[0];
        s_netWait = s_netWait && m.port[0];
        s_wait = 30000;
        return;
    }
    if (!DialReady(m.rssi, m.mode, m.sim))   // the network not found yet (its LED blinking): no dial, no wait
        return;
    if (s_netWait) {   // asked by hand meanwhile: now
        VLog(L"модем: сеть найдена");
        ModemNet();
        return;
    }
    if (s_netHeld || (LONG)(GetTickCount() - s_next) < 0)
        return;
    s_next = GetTickCount() + s_wait;
    s_wait = s_wait < 150000 ? s_wait * 2 : 300000;
    VLog(L"модем: автоподключение");
    ModemNet();
#endif
}
