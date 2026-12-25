// plugpage.h - the add-ons page (the user 2026-11-30): the bottom bar's "Add-ons" button in place of the add-ons'
// own ones, shown with at least one add-on; on the page their tiles, 4 x 2. A tap on a tile opens the add-on's screen
// with nav=1 (Android Auto: its own window), else its first one (VestaSmartHome: its settings); an add-on switched
// off, not connected or with no screen - "Settings -> Add-ons" (its switch there).
#pragma once

enum { kPlugTileSettings = -1 };
int PlugTileScreen(bool connected, bool off, int ns, const bool* nav);   // the screen's index, or kPlugTileSettings

// An add-on that ended by itself - its "Exit" ("bye"), a crash - is started again by its tile and opens then (the
// tester 2026-12-25: after "Exit" the tile led to its switch, off and on by hand). met: it was connected since
// VestaHome started; one never seen alive still leads to the settings.
bool PlugTileStarts(bool connected, bool off, bool met, bool ours);   // ours: its folder known, it can be started
bool PlugTileWaits(unsigned long since, unsigned long now);           // since: its start by the tile (0 none)
