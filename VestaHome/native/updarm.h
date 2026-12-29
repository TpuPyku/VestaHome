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

// What "Обновить" puts (the user 2026-12-08: the navigator added later - the PC program's set written again, its
// VestaHome may be older than the one installed): all (VestaHome, its loaders, the set), only the set's programs
// (VestaHome and the loaders as they are: \SDMMC\VestaBundle.only for the installer), or nothing.
enum { UPDGO_NONE, UPDGO_ALL, UPDGO_SET };
#define UPD_SET_ONLY_FROM "2.0.261225.13"   // the first installer that takes the set alone and leaves the programs
                                            // newer on the unit (the user 2026-12-25); an older one could put old ones

// cmp: the card's VestaHome against the installed (>0 newer); set: a set there still to install; setOnly: its
// installer knows the set alone (UPD_SET_ONLY_FROM)
static int UpdGoWhat(int cmp, bool set, bool setOnly)
{
    if (cmp > 0)
        return UPDGO_ALL;
    if (set && setOnly)
        return UPDGO_SET;
    return set && cmp == 0 ? UPDGO_ALL : UPDGO_NONE;
}


// The update screen opened by itself when a card is put in (UpdTaken): what "Обновить" puts (go), the card's VestaHome against
// mine (cmp) - not for a set older than mine: a stale card's (vhcan21 2026-12-17: the 14.12 set, never "installed" as
// a set - VestaHome put by its installer -, offered to 16.12); "О системе" still shows it. seen: this set offered already with VestaHome the same
// (VL18 2026-12-29: VestaHome up to date, the set not marked installed on the card - offered at each card put in)
static bool UpdAutoOffer(int go, int cmp, bool seen)
{
    return go != UPDGO_NONE && (cmp > 0 || (cmp == 0 && !seen));
}
#endif
