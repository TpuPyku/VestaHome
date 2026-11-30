// plugpage.cpp - the add-ons page (plugpage.h)
#include "plugpage.h"

int PlugTileScreen(bool connected, bool off, int ns, const bool* nav)
{
    if (!connected || off || ns <= 0)
        return kPlugTileSettings;
    for (int s = 0; s < ns; s++)
        if (nav[s])
            return s;
    return 0;
}
