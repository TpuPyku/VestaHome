// saverdark.cpp - the saver "black" (saverdark.h)
#include "saverdark.h"

bool SaverDarkWanted(bool saverShown, bool black, bool camera, bool call, DWORD sinceSaverMs)
{
    return saverShown && black && !camera && !call && sinceSaverMs >= kSaverDarkMs;
}
