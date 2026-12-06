// VestaStub in place of the CAN panel's can_panel.exe (the user 2026-12-04: "заглушка для can_panel.exe", VestaHome's
// switch "CAN-панель при запуске", on by default). The installer renames the panel can_panel_orig.exe beside it and
// puts this same exe as can_panel.exe (\Windows\Init.exe starts it after the shell); started under that name the
// loader does only this: the flag \SDMMC\CanPanel.off (VestaHome's switch off) - nothing, else the original. Pure:
// the files are the loader's (stub.cpp).
#ifndef PANELSTUB_H
#define PANELSTUB_H
#include <wchar.h>
#include <string.h>

enum { PANEL_NOT, PANEL_START, PANEL_OFF, PANEL_NONE };   // not the panel's stub / start the original / off / none

static const wchar_t kPanelStubName[] = L"can_panel.exe", kPanelOrigName[] = L"can_panel_orig.exe",
                     kPanelFlagName[] = L"CanPanel.off";

static const wchar_t* PanelBase(const wchar_t* path)   // the file's name in a path
{
    const wchar_t* n = wcsrchr(path, L'\\');
    return n ? n + 1 : path;
}

// self: this exe's path; off: the flag there; origThere: can_panel_orig.exe beside it
static int PanelStubVerdict(const wchar_t* self, bool off, bool origThere)
{
    if (_wcsicmp(PanelBase(self), kPanelStubName))
        return PANEL_NOT;
    if (off)
        return PANEL_OFF;
    return origThere ? PANEL_START : PANEL_NONE;
}

// A file's path beside self, cut to cap
static void PanelBeside(const wchar_t* self, const wchar_t* name, wchar_t* out, int cap)
{
    int dir = (int)(PanelBase(self) - self);
    _snwprintf(out, cap - 1, L"%.*s%s", dir, self, name);
    out[cap - 1] = 0;
}

// The original's path beside self, cut to cap
static void PanelStubOrig(const wchar_t* self, wchar_t* out, int cap)
{
    PanelBeside(self, kPanelOrigName, out, cap);
}

// VestaHome's switch off: its flag beside self (\ResidentFlash\CAN\CanPanel.off; the user 2026-12-06: the panel
// started, the switch back on - \SDMMC, the flag's old place, came up too late on that unit), cut to cap
static void PanelStubFlag(const wchar_t* self, wchar_t* out, int cap)
{
    PanelBeside(self, kPanelFlagName, out, cap);
}

// The panel's process: under its own name, or the original's once our stub is in place
static bool PanelProcIs(const wchar_t* name)
{
    return !_wcsicmp(name, kPanelStubName) || !_wcsicmp(name, kPanelOrigName);
}

#endif
