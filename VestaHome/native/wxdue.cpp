// wxdue.cpp - when the weather is asked again (wxdue.h)
#include "wxdue.h"

bool WxDue(bool have, bool ok, DWORD sinceData, DWORD sinceTry, bool netCame)
{
    if (have && ok)
        return sinceData > kWxEveryMs;
    return netCame || sinceTry > kWxRetryMs;
}
