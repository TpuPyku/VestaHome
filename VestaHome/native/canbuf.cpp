// canbuf.cpp - see canbuf.h
#include <string.h>
#include "canbuf.h"

bool CanBufPut(CanBuf* b, const char* s, int len)
{
    if (len > kCanBufMax - b->n) {
        b->lost += len;
        return false;
    }
    memcpy(b->a + b->n, s, len);
    b->n += len;
    return true;
}

int CanBufTake(CanBuf* b, char* out)
{
    int n = b->n;
    memcpy(out, b->a, n);
    b->n = 0;
    return n;
}
