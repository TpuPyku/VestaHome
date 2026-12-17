// netlogo.h - the internet radio station's logo (the user 2026-12-17: once its stream is ready, from radio-browser.info,
// kept in a file): the file's key, the catalogue's requests for it, the picture in the answer. Pure: no network, no
// files (vh_netlogo.inc does those).
#pragma once
#include "netcat.h"

enum { kNlKey = 9, kNlSteps = 3 };

// The logo file's name without its extension: a catalogue station's by its id, ours by its address (8 hex digits of
// a hash); "" - no address.
void NlKey(const NcStation& s, char* key);
// The catalogue's request of step 0 (by the id), 1 (by the address), 2 (by the exact name); "" - the station has
// nothing for that step (ours: no id), no step, or no room.
void NlPath(const NcStation& s, int step, char* out, int cap);
// The answer's first station with a picture by http(s) without a port: its host, path ("/" at least), https or not.
bool NlFavicon(const char* json, char* host, int hostCap, char* path, int pathCap, bool* tls);
