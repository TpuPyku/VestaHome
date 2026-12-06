// plugscr.h - an add-on's described screen (vh_plugins.inc): its pages and the window of an item's full text.
// Pages (the user 2026-12-02: back from a detail screen - the same page, not the first): each screen keeps its own,
// opening a screen starts it at the first, coming back shows the page it was left on; the screen re-described
// shorter (screen.clear + items) shows its last page, the kept number untouched (the items may still be coming).
// The full text (the same day: descriptions cut in their row): a tap on an item whose text is cut opens a window
// of its whole label, sub and value - only items without a tap of their own (button, row, text keep theirs).
#pragma once

int  PlugPageShown(int page, int n, int per);          // the page drawn: the kept one within the screen's pages now
int  PlugPageTurn(int page, int dir, int n, int per);  // the arrows: from the page shown, within the pages
bool PlugOwnTap(const wchar_t* type);                  // the item's row has an action of its own (button, row, text)
bool PlugValueIsText(const wchar_t* type);             // its value is shown as text (not a switch's, a seg's index)
