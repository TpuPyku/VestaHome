// plugpage.h - the add-ons page (the user 2026-11-30): the bottom bar's "Add-ons" button in place of the add-ons'
// own ones, shown with at least one add-on; on the page their tiles, 4 x 2. A tap on a tile opens the add-on's screen
// with nav=1 (Android Auto: its own window), else its first one (VestaSmartHome: its settings); an add-on switched
// off, not connected or with no screen - "Settings -> Add-ons" (its switch there).
#pragma once

enum { kPlugTileSettings = -1 };
int PlugTileScreen(bool connected, bool off, int ns, const bool* nav);   // the screen's index, or kPlugTileSettings
