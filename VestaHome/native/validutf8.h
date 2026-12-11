// validutf8.h - whether bytes (with a zero) are UTF-8: the stations' titles (vh_netradio.inc), the text editor's
// files (textdoc.cpp).
#pragma once

inline bool ValidUtf8(const unsigned char* s)
{
    while (*s) {
        int n = *s < 0x80 ? 0 : (*s & 0xE0) == 0xC0 ? 1 : (*s & 0xF0) == 0xE0 ? 2 : (*s & 0xF8) == 0xF0 ? 3 : -1;
        if (n < 0)
            return false;
        s++;
        for (; n > 0; n--, s++)
            if ((*s & 0xC0) != 0x80)
                return false;
    }
    return true;
}
