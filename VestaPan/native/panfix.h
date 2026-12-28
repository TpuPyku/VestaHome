// panfix.h - the BT modem's hang cured at its root (found on the desk unit 2026-12-28, the kernel's own stacks).
//
// The phone's PAN link up, xbtprot.dll registers the network adapter BTCENDIS1 on its PAN thread; TCP/IP, binding to
// it, asks for the packet filter and waits for ever. BTCENDIS answers only after the phone has answered a BNEP
// "filter multi address" message (PAN_UserFilterMultiAddr). No answer from the phone: the PAN thread stands inside
// NdisRegisterAdapter, so it never sees the link's end either; NDIS's lock is held, so the Wi-Fi switch stands too,
// holding the power manager's lock, and after it every driver's loading. BNEP does not need that message at all.
//
// So BTCENDIS gets, in place of PAN_UserFilterMultiAddr, a function that sends nothing and answers "done". It takes the
// pointer from PAN_Register, and that one from a table in xbtprot.dll's data: one word there is replaced - only in the
// very build known here. Pure: tested on the PC against the real DLL (test_panfix.cpp).
#ifndef PANFIX_H
#define PANFIX_H

// On in this boot: the event VPF_Init leaves. (The registry's Result alone lies: a reboot by command keeps the registry
// and \Windows - the desk unit, 2026-12-28.)
#define VPAN_ON_EVENT L"VestaPanOn"

enum { kPanTableRva = 0x945F4, kPanRegisterRva = 0x7EF28, kPanFilterRva = 0x7F96C };
enum { kPanTableId = 2, kPanTableReg = 2 };   // the table: [0] its kind, 2 (PAN); [2] PAN_Register

typedef unsigned long (*PanFilterFn)(unsigned long count, void* addrs);
typedef unsigned long (*PanRegisterFn)(void* rx, void* txDone, void* filterDone, void** tx, PanFilterFn* filter);

// The table (XBT1:'s answer to 0x222440) belongs to the known build of xbtprot.dll and nobody has changed it.
inline bool PanFixKnown(const unsigned long* table)
{
    struct Word { unsigned long rva, value; };
    static const Word kCode[] = {
        { 0x7EF28, 0xE92D41F0 }, { 0x7EF54, 0xE58E8000 }, { 0x7EF58, 0xE3A00000 }, { 0x7EF5C, 0xE8BD81F0 },
        { 0x7F96C, 0xE92D43F0 }, { 0x7F984, 0xE59837E0 }, { 0x7F988, 0xE3530005 },   // (cmp r3, #5: the link's state)
    };
    const unsigned char* base = (const unsigned char*)table - kPanTableRva;
    if (((unsigned long)base & 0xFFFF) || table[0] != kPanTableId ||
        table[kPanTableReg] != (unsigned long)base + kPanRegisterRva)
        return false;
    for (unsigned i = 0; i < sizeof(kCode) / sizeof(kCode[0]); i++)
        if (*(const unsigned long*)(base + kCode[i].rva) != kCode[i].value)
            return false;
    return *(const unsigned long*)(base + 0x7EF60) == (unsigned long)base + kPanFilterRva;
}

inline unsigned long PanNoFilter(unsigned long, void*)   // (0: done at once; the original's 2: the answer comes later)
{
    return 0;
}

static PanRegisterFn s_panRegister;   // the original

static unsigned long PanRegisterHook(void* rx, void* txDone, void* filterDone, void** tx, PanFilterFn* filter)
{
    unsigned long r = s_panRegister(rx, txDone, filterDone, tx, filter);
    *filter = PanNoFilter;
    return r;
}

// True: every PAN connect from now on goes without the filter message.
static bool PanFixApply(unsigned long* table)
{
    if (!PanFixKnown(table))
        return false;
    s_panRegister = (PanRegisterFn)table[kPanTableReg];
    table[kPanTableReg] = (unsigned long)PanRegisterHook;
    return true;
}

#endif
