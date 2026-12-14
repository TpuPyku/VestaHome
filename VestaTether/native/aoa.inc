// aoa.inc - Android Auto by cable (2026-11-15, the user: "AA, если открыт VestaAuto", else tethering), part of
// vtether.cpp. While VestaAuto runs (it holds the mutex VestaAuto_AA) a phone that comes is switched into accessory
// mode (Android Open Accessory: requests 51, 52, 53 - as VestaAuto/tools/aa_bench.py on the PC); it comes again as
// 18D1:2D00..2D05, and its accessory interface (FF/FF/00, a bulk pair) becomes the stream device AOA1: - ReadFile and
// WriteFile there are the phone's bulk transfers, for VestaAuto's Android Auto session.

enum { AOA_GET_PROTOCOL = 51, AOA_SEND_STRING = 52, AOA_START = 53 };
static const char* const kAoaStrings[6] = { "Android", "Android Auto", "Android Auto", "2.0.1",
                                            "https://github.com/TpuPyku/VestaAuto", "VestaAuto-0001" };
static DWORD s_aoaReadMs = 1000;   // a read with nothing from the phone ends with 0 after it
static DWORD s_aoaWriteMs = 3000;

static bool AaWanted()   // VestaAuto is open
{
    HANDLE m = CreateMutex(NULL, FALSE, L"VestaAuto_AA");
    bool open = m && GetLastError() == ERROR_ALREADY_EXISTS;
    if (m)
        CloseHandle(m);
    return open;
}

static bool IsId(LPCUSB_DEVICE dev, int vid, int pidFrom, int pidTo)   // its VID, its PID within those
{
    return dev->Descriptor.idVendor == vid && dev->Descriptor.idProduct >= pidFrom && dev->Descriptor.idProduct <= pidTo;
}

static bool IsAccessory(LPCUSB_DEVICE dev)
{
    return IsId(dev, 0x18D1, 0x2D00, 0x2D05);
}

static bool IsAoaItf(LPCUSB_INTERFACE itf)
{
    return IsBulkItf(itf, 0xFF, 0xFF, 0);
}

// The Carlinkit adapter (CPC200-CCPA / Autokit, 2026-12-14: VestaAuto/tools/cpc_probe.py on the PC): 1314:1520/1521,
// first a composite (its vendor interface FF/F0 + a flash drive), after its set-up the vendor interface alone; that
// interface's bulk pair is the stream device CPB1: (the same as AOA1:), the adapter's frames are VestaAuto's.
static bool IsCarlinkit(LPCUSB_DEVICE dev)
{
    return IsId(dev, 0x1314, 0x1520, 0x1521);
}

static bool IsCpbItf(LPCUSB_INTERFACE itf)   // (its protocol not looked at)
{
    return IsBulkItf(itf, 0xFF, 0xF0, -1);
}

// The phone asked to come again as an accessory: false - it has no accessory mode (or refused)
// The accessory mode's version the device tells (0: none - not Android: a modem, a flash drive). Every Android phone
// answers it, whatever its maker (2026-11-15: the makers' keys bring other devices of theirs here too).
static int AoaVersion(USB_HANDLE h, LPCUSB_FUNCS f)
{
    u8 ver[2] = { 0, 0 };
    DWORD got = 0;
    if (!Request(h, f, USB_REQUEST_VENDOR, true, AOA_GET_PROTOCOL, 0, ver, 2, &got) || got < 2)
        return 0;
    return ver[0] | ver[1] << 8;
}

static bool SwitchToAccessory(USB_HANDLE h, LPCUSB_FUNCS f)
{
    DWORD got = 0;
    int ver = AoaVersion(h, f);
    if (!ver) {
        Log(L"AOA: телефон не умеет режим аксессуара - как обычно");
        return false;
    }
    for (WORD i = 0; i < 6; i++)
        if (!Request(h, f, USB_REQUEST_VENDOR, false, AOA_SEND_STRING, i, (void*)kAoaStrings[i], (WORD)(strlen(kAoaStrings[i]) + 1), &got))
            return false;
    if (!Request(h, f, USB_REQUEST_VENDOR, false, AOA_START, 0, NULL, 0, &got))
        return false;
    Log(L"AOA: VestaAuto открыт - телефон переводится в Android Auto (AOA %u)", ver);
    return true;
}

// ---- a phone already here when VestaAuto opens (HU 2026-11-15-2: plugged in 20 s before the screen was, never
// switched): while we hold a phone, a thread watches for VestaAuto and switches it then. One phone at a time.

static USB_HANDLE    s_waitH;
static LPCUSB_FUNCS  s_waitF;
static HANDLE        s_waitT;
static volatile bool s_waitStop;
static DWORD         s_waitMs = 500;

static DWORD WINAPI WaitAa(LPVOID)
{
    while (!s_waitStop) {
        if (AaWanted()) {
            SwitchToAccessory(s_waitH, s_waitF);
            return 0;
        }
        Sleep(s_waitMs);
    }
    return 0;
}

static void WaiterStart(USB_HANDLE h, LPCUSB_FUNCS f)
{
    if (s_waitT)
        return;
    s_waitH = h;
    s_waitF = f;
    s_waitStop = false;
    s_waitT = CreateThread(NULL, 0, WaitAa, NULL, 0, NULL);
}

static void WaiterStop()   // (the phone gone: before its handle is)
{
    if (!s_waitT)
        return;
    s_waitStop = true;
    WaitForSingleObject(s_waitT, INFINITE);
    CloseHandle(s_waitT);
    s_waitT = NULL;
}

static bool IsPhoneLike(LPCUSB_CONFIGURATION cfg)   // MTP / PTP or a vendor's interface: a phone in its ordinary mode
{
    for (DWORD i = 0; cfg && i < cfg->dwNumInterfaces; i++) {
        BYTE c = ItfAt(cfg, i)->Descriptor.bInterfaceClass;
        if (c == 0x06 || c == 0xFF)
            return true;
    }
    return false;
}

static BOOL WINAPI IdleNotify(LPVOID, DWORD code, LPDWORD*, LPDWORD*, LPDWORD*, LPDWORD*)
{
    if (code != USB_CLOSE_DEVICE)
        return FALSE;
    WaiterStop();
    Log(L"телефон отключён");
    return TRUE;
}

static void HoldIdle(USB_HANDLE h, LPCUSB_FUNCS f, LPBOOL accept)   // held only to be switched later (nothing else
{                                                                  // on the unit takes MTP)
    f->lpRegisterNotificationRoutine(h, IdleNotify, NULL);
    *accept = TRUE;
    Log(L"телефон: жду - откройте экран Android Auto, и он перейдёт в Android Auto");
}

// The phone's bytes (HU 2026-11-15-3: a read that timed out aborted its transfer, the unit's USBD lost the bytes in it
// and the session stood after the services): one thread keeps a transfer from the phone always under way, never
// aborted while the phone is here, and puts what comes into a ring; AOA1:'s reads take from there.
enum { kAoaChunk = 16384, kAoaRing = 262144 };   // (a transfer: whole packets of 512; the ring: a video frame and more)

struct AoaDev;
struct StreamKind {   // a device whose bulk pair is a stream device of ours: AOA1: (a phone), CPB1: (the Carlinkit adapter)
    AoaDev* volatile* slot;              // the one of that kind here (one at a time)
    bool (*is)(LPCUSB_INTERFACE);        // its interface
    const wchar_t *key, *prefix;         // the stream device's: Drivers\<key>, <prefix>1:
    const wchar_t *ready, *none, *gone;  // the log's lines
};

struct AoaDev {
    const StreamKind* kind;
    USB_HANDLE       h;
    LPCUSB_FUNCS     f;
    volatile bool    gone;
    USB_PIPE         in, out;
    HANDLE           stream;   // AOA1:
    volatile LONG    busy;     // reads and writes under way
    HANDLE           reader, came;   // the reading thread; set when bytes come (or the phone goes)
    CRITICAL_SECTION ringCs;
    int              head, len;      // the ring's bytes: from head, len of them
    u8               chunk[kAoaChunk], ring[kAoaRing];
};

static int RingRoom(AoaDev* d)
{
    EnterCriticalSection(&d->ringCs);
    int room = kAoaRing - d->len;
    LeaveCriticalSection(&d->ringCs);
    return room;
}

static void RingPut(AoaDev* d, const u8* p, int n)   // (room checked by the only writer)
{
    EnterCriticalSection(&d->ringCs);
    for (int i = 0; i < n; i++)
        d->ring[(d->head + d->len + i) % kAoaRing] = p[i];
    d->len += n;
    LeaveCriticalSection(&d->ringCs);
    SetEvent(d->came);
}

static int RingGet(AoaDev* d, u8* p, int cap)
{
    EnterCriticalSection(&d->ringCs);
    int n = d->len < cap ? d->len : cap;
    for (int i = 0; i < n; i++)
        p[i] = d->ring[(d->head + i) % kAoaRing];
    d->head = (d->head + n) % kAoaRing, d->len -= n;
    LeaveCriticalSection(&d->ringCs);
    return n;
}

static DWORD WINAPI AoaReader(LPVOID param)
{
    AoaDev* d = (AoaDev*)param;
    while (!d->gone) {
        if (RingRoom(d) < kAoaChunk) {   // (the session behind: the phone waits)
            Sleep(10);
            continue;
        }
        DWORD got = 0;
        bool ok = Bulk(d, d->in, true, d->chunk, kAoaChunk, &got, INFINITE);
        if (got && !d->gone)
            RingPut(d, d->chunk, (int)got);
        else if (!ok && !d->gone)
            Sleep(50);   // (an error with the phone still here: not a spin)
    }
    return 0;
}

static AoaDev* volatile s_aoa;   // one phone at a time
static AoaDev* volatile s_cpb;   // one adapter
static const StreamKind kAoaKind = { &s_aoa, IsAoaItf, L"VestaAOA", L"AOA", L"AOA: аксессуар Android Auto - AOA1: готов",
                                     L"AOA: аксессуар есть, AOA1: не создан", L"AOA: телефон отключён" };
static const StreamKind kCpbKind = { &s_cpb, IsCpbItf, L"VestaCPB", L"CPB", L"Carlinkit: адаптер - CPB1: готов",
                                     L"Carlinkit: адаптер есть, CPB1: не создан", L"Carlinkit: адаптер отключён" };
static CRITICAL_SECTION s_aoaCs;
static volatile LONG s_aoaCsOn;

static void AoaLock()
{
    if (!InterlockedExchange((LONG*)&s_aoaCsOn, 1))   // (the first user: the attach, before any open)
        InitializeCriticalSection(&s_aoaCs);
    EnterCriticalSection(&s_aoaCs);
}

#ifdef UNDER_CE
static HANDLE StreamOn(const StreamKind& sk)   // AOA1: / CPB1: of this same DLL (the key: the unit's registry is new at each start)
{
    HKEY k;
    DWORD disp, index = 1;
    wchar_t key[40];
    _snwprintf(key, 40, L"Drivers\\%s", sk.key);
    if (RegCreateKeyEx(HKEY_LOCAL_MACHINE, key, 0, NULL, 0, 0, NULL, &k, &disp) != ERROR_SUCCESS)
        return NULL;
    RegSetValueEx(k, L"Dll", 0, REG_SZ, (const BYTE*)L"VestaTether.dll", sizeof(L"VestaTether.dll"));
    RegSetValueEx(k, L"Prefix", 0, REG_SZ, (const BYTE*)sk.prefix, (DWORD)(wcslen(sk.prefix) + 1) * sizeof(wchar_t));
    RegSetValueEx(k, L"Index", 0, REG_DWORD, (const BYTE*)&index, sizeof(index));
    RegCloseKey(k);
    return ActivateDeviceEx(key, NULL, 0, NULL);
}

static void StreamOff(HANDLE s)
{
    if (s)
        DeactivateDevice(s);
}
#else
static HANDLE StreamOn(const StreamKind&) { return (HANDLE)1; }   // (the PC's tests call AOA_* / CPB_* themselves)
static void StreamOff(HANDLE) {}
#endif

static BOOL WINAPI AoaNotify(LPVOID param, DWORD code, LPDWORD*, LPDWORD*, LPDWORD*, LPDWORD*)
{
    if (code != USB_CLOSE_DEVICE)
        return FALSE;
    AoaDev* d = (AoaDev*)param;
    AoaLock();
    d->gone = true;
    *d->kind->slot = NULL;
    LeaveCriticalSection(&s_aoaCs);
    if (d->came)
        SetEvent(d->came);   // (a read waiting ends)
    if (d->reader) {   // (its transfer ends within a slice of Bulk's wait)
        WaitForSingleObject(d->reader, INFINITE);
        CloseHandle(d->reader);
    }
    while (d->busy)
        Sleep(20);
    if (d->came)
        CloseHandle(d->came);
    DeleteCriticalSection(&d->ringCs);
    StreamOff(d->stream);
    if (d->in)
        d->f->lpClosePipe(d->in);
    if (d->out)
        d->f->lpClosePipe(d->out);
    Log(L"%s", d->kind->gone);
    free(d);
    return TRUE;
}

static void StartStream(const StreamKind& kind, USB_HANDLE h, LPCUSB_FUNCS f, LPCUSB_INTERFACE itf, LPBOOL accept)
{
    AoaDev* d = (AoaDev*)calloc(1, sizeof(AoaDev));
    if (!d)
        return;
    d->kind = &kind;
    d->h = h;
    d->f = f;
    InitializeCriticalSection(&d->ringCs);
    d->came = CreateEvent(NULL, FALSE, FALSE, NULL);
    d->in = f->lpOpenPipe(h, &FindEp(itf, true)->Descriptor);
    d->out = f->lpOpenPipe(h, &FindEp(itf, false)->Descriptor);
    f->lpRegisterNotificationRoutine(h, AoaNotify, d);
    *accept = TRUE;
    AoaLock();
    *kind.slot = d;
    LeaveCriticalSection(&s_aoaCs);
    d->stream = d->in && d->out && d->came ? StreamOn(kind) : NULL;
    d->reader = d->stream ? CreateThread(NULL, 0, AoaReader, d, 0, NULL) : NULL;
    Log(L"%s", d->stream ? kind.ready : kind.none);
}

// A device of that kind: its interface (given, or found in the whole device) taken when none of its kind is here
static BOOL TakeStream(const StreamKind& kind, USB_HANDLE h, LPCUSB_FUNCS f, LPCUSB_INTERFACE itf, LPCUSB_DEVICE dev, LPBOOL accept)
{
    LPCUSB_INTERFACE mine = PickItf(itf, dev->lpActiveConfig, kind.is);
    if (mine && !*kind.slot)
        StartStream(kind, h, f, mine, accept);
    return TRUE;
}

// ---- AOA1:, CPB1: (a stream driver's entry points; the device manager loads this DLL once more - the same module, the
// same s_aoa, s_cpb)

static AoaDev* AoaTake(AoaDev* volatile* slot)   // the device, held for one transfer; NULL - gone
{
    AoaLock();
    AoaDev* d = *slot;
    if (d)
        InterlockedIncrement((LONG*)&d->busy);
    LeaveCriticalSection(&s_aoaCs);
    return d;
}

// What the reading thread has, waited for at most s_aoaReadMs: 0 - nothing in time, -1 - the device gone
static DWORD AoaRead(AoaDev* volatile* slot, u8* buf, DWORD len)
{
    AoaDev* d = AoaTake(slot);
    if (!d)
        return (DWORD)-1;
    int n = 0;
    for (DWORD t0 = GetTickCount(); !(n = RingGet(d, buf, (int)len)) && !d->gone;) {
        DWORD waited = GetTickCount() - t0;
        if (waited >= s_aoaReadMs)
            break;
        WaitForSingleObject(d->came, s_aoaReadMs - waited);
    }
    bool gone = d->gone;
    InterlockedDecrement((LONG*)&d->busy);
    return n ? (DWORD)n : gone ? (DWORD)-1 : 0;
}

static DWORD AoaWrite(AoaDev* volatile* slot, const void* buf, DWORD len)
{
    AoaDev* d = AoaTake(slot);
    if (!d)
        return (DWORD)-1;
    DWORD got = 0;
    bool ok = Bulk(d, d->out, false, (void*)buf, len, &got, s_aoaWriteMs);
    bool gone = d->gone;
    InterlockedDecrement((LONG*)&d->busy);
    return gone || !ok ? (DWORD)-1 : got;
}

extern "C" DWORD AOA_Init(DWORD) { return 1; }
extern "C" BOOL AOA_Deinit(DWORD) { return TRUE; }
extern "C" DWORD AOA_Open(DWORD, DWORD, DWORD) { return s_aoa ? 1 : 0; }
extern "C" BOOL AOA_Close(DWORD) { return TRUE; }
extern "C" DWORD AOA_Read(DWORD, LPVOID buf, DWORD len) { return AoaRead(&s_aoa, (u8*)buf, len); }
extern "C" DWORD AOA_Write(DWORD, LPCVOID buf, DWORD len) { return AoaWrite(&s_aoa, buf, len); }
extern "C" DWORD AOA_Seek(DWORD, long, DWORD) { return (DWORD)-1; }
extern "C" BOOL AOA_IOControl(DWORD, DWORD, PBYTE, DWORD, PBYTE, DWORD, PDWORD) { return FALSE; }

extern "C" DWORD CPB_Init(DWORD) { return 1; }
extern "C" BOOL CPB_Deinit(DWORD) { return TRUE; }
extern "C" DWORD CPB_Open(DWORD, DWORD, DWORD) { return s_cpb ? 1 : 0; }
extern "C" BOOL CPB_Close(DWORD) { return TRUE; }
extern "C" DWORD CPB_Read(DWORD, LPVOID buf, DWORD len) { return AoaRead(&s_cpb, (u8*)buf, len); }
extern "C" DWORD CPB_Write(DWORD, LPCVOID buf, DWORD len) { return AoaWrite(&s_cpb, buf, len); }
extern "C" DWORD CPB_Seek(DWORD, long, DWORD) { return (DWORD)-1; }
extern "C" BOOL CPB_IOControl(DWORD, DWORD, PBYTE, DWORD, PBYTE, DWORD, PDWORD) { return FALSE; }
