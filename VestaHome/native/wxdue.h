// wxdue.h - when the weather is asked again (home.cpp's timer): every 30 min while it is good; after a failure or with
// no data in 5 min - and at once when the internet has just come (a tester 2026-12-01: through the phone's Bluetooth
// it came after the start's try, and the widget stayed old until a tap)
#pragma once
#include <windows.h>

enum { kWxEveryMs = 1800000, kWxRetryMs = 300000 };

// ok: the last answer good; sinceData - ms since its data, sinceTry - since the last try; netCame - the internet has
// just come (none a moment ago)
bool WxDue(bool have, bool ok, DWORD sinceData, DWORD sinceTry, bool netCame);
