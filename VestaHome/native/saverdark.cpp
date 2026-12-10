// saverdark.cpp - the saver "black" (saverdark.h)
#include "saverdark.h"

bool SaverDarkWanted(bool saverShown, bool black, bool camera, bool call, DWORD sinceSaverMs)
{
    return saverShown && black && !camera && !call && sinceSaverMs >= kSaverDarkMs;
}

bool SaverIdleRestart(bool never, bool cameFront, bool call)
{
    return never || cameFront || call;
}
