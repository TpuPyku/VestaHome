// VestaPan.dll - VestaHome's cure for the hanging BT modem and Wi-Fi (panfix.h tells the story). A stream driver of the
// kernel's (no user process: xbtprot.dll lives there), loaded once by VestaHome before the first BT modem connect;
// all its work is one word replaced in VPF_Init. The result: HKLM\Drivers\VestaPan "Result" (enum below).
#include <windows.h>
#include "panfix.h"

enum { VPF_ON = 1, VPF_NO_STACK = 2, VPF_OTHER_BUILD = 3 };

static DWORD Apply()
{
    HANDLE h = CreateFile(L"XBT1:", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return VPF_NO_STACK;
    unsigned long* table = NULL;
    DWORD got = 0, r = VPF_NO_STACK;
    if (DeviceIoControl(h, 0x222440, NULL, 0, &table, sizeof(table), &got, NULL) && got == sizeof(table) && table) {
        __try {
            r = PanFixApply(table) ? VPF_ON : VPF_OTHER_BUILD;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            r = VPF_OTHER_BUILD;
        }
    }
    CloseHandle(h);
    return r;
}

extern "C" {

BOOL WINAPI DllMain(HANDLE, DWORD, LPVOID)
{
    return TRUE;
}

DWORD VPF_Init(LPCTSTR, LPCVOID)
{
    DWORD r = Apply();
    HKEY k;
    if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, L"Drivers\\VestaPan", 0, 0, &k) == ERROR_SUCCESS) {
        RegSetValueEx(k, L"Result", 0, REG_DWORD, (const BYTE*)&r, sizeof(r));
        RegCloseKey(k);
    }
    if (r == VPF_ON) {
        LoadLibrary(L"VestaPan.dll");   // (the stack calls into this DLL now: never unloaded)
        CreateEvent(NULL, TRUE, TRUE, VPAN_ON_EVENT);   // (kept till the reboot)
    }
    return r == VPF_ON;
}

BOOL VPF_Deinit(DWORD)
{
    return TRUE;
}

DWORD VPF_Open(DWORD, DWORD, DWORD)
{
    return 0;
}

BOOL VPF_Close(DWORD)
{
    return TRUE;
}

BOOL VPF_IOControl(DWORD, DWORD, PBYTE, DWORD, PBYTE, DWORD, PDWORD)
{
    return FALSE;
}

}
