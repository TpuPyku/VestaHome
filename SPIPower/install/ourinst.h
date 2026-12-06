// ourinst.h - our installer known in a file by its mark (VHINSTVER:, VH_INST_MARK of vh_version.h): the installer
// (an older copy of itself as SwDnl.exe on the card, replaced when arming) and VestaStub (the copy left after a
// successful boot job, removed) - never a file by its name alone. Needs windows.h and bootarm.h before it.
#pragma once

inline bool IsOurInstaller(const wchar_t* path)
{
    HANDLE h = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    static char buf[65536];
    BootMarkScan sc;
    BootMarkInit(&sc, "VHINSTVER:");
    DWORD got = 0;
    bool found = false;
    while (!found && ReadFile(h, buf, sizeof(buf), &got, NULL) && got > 0)
        found = BootMarkFeed(&sc, buf, (int)got);
    CloseHandle(h);
    return found;
}
