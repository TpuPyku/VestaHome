// updarm.h - "Обновить" (vh_update.inc) asks the installer first (VestaHomeInstall.exe vh-arm, the user 2026-12-06:
// "Обновить" put VestaHome alone, the loaders only by «Установить»): its exit code -> what follows. Pure.
#ifndef UPDARM_H
#define UPDARM_H

enum {
    UPDARM_ARMED,         // the boot install armed (the loaders change): the card stays in till VestaHome is up
    UPDARM_SILENT,        // the same loaders: the loader's job, VestaHome alone
    UPDARM_SILENT_ONLY,   // not armed (no SD card, the gate, an older installer...): the job, the loaders not new
    UPDARM_UNKNOWN        // the installer still running: not known - nothing more (it may arm yet)
};

// started: the installer run; finished: it ended in the wait; code: its exit code
static int UpdArmWhat(bool started, bool finished, unsigned long code)
{
    if (started && !finished)
        return UPDARM_UNKNOWN;
    if (!started || code > 1)
        return UPDARM_SILENT_ONLY;
    return code == 0 ? UPDARM_ARMED : UPDARM_SILENT;
}

#endif
