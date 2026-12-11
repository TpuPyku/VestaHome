// textfile.cpp - a whole file into memory and its UTF-8 lines (textfile.h).
#include "textfile.h"
#include <stdlib.h>
#include <string.h>

char* ReadAll(const wchar_t* path, DWORD* size)
{
    HANDLE h = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return NULL;
    DWORD n = GetFileSize(h, NULL), got = 0;
    char* buf = n == 0xFFFFFFFF ? NULL : (char*)malloc(n + 1);
    if (buf && !ReadFile(h, buf, n, &got, NULL)) {
        free(buf);
        buf = NULL;
    }
    CloseHandle(h);
    if (buf) {
        buf[got] = 0;
        *size = got;
    }
    return buf;
}

char* Utf8Text(char* buf)
{
    unsigned char* u = (unsigned char*)buf;
    return u[0] == 0xEF && u[1] == 0xBB && u[2] == 0xBF ? buf + 3 : buf;
}

bool NextUtf8Line(char** p, wchar_t* line, int cap)
{
    if (!**p)
        return false;
    char* end = strchr(*p, '\n');
    if (end)
        *end = 0;
    if (MultiByteToWideChar(CP_UTF8, 0, *p, -1, line, cap) <= 0)
        line[0] = 0;
    *p = end ? end + 1 : *p + strlen(*p);
    return true;
}
