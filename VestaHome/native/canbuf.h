// canbuf.h - can.log through memory (the user 2026-12-17; VL7 07.12: the record written line by line from the port's
// thread held the GPS lock over each write to the card - frames up to 3 s). The port's thread puts into the buffer, a
// writer thread takes all of it once a second and writes it to the card outside any lock. Pure.
#pragma once

enum { kCanBufMax = 32 * 1024 };   // ~ 10 s of the stream's changes at most between two writes

struct CanBuf {
    char     a[kCanBufMax];
    int      n;
    unsigned lost;                 // bytes not put: no room (the card slower than the stream)
};

// Appends len bytes (0 <= len); no room for all of them - nothing put, the bytes counted lost. Returns whether put.
bool CanBufPut(CanBuf* b, const char* s, int len);
// Moves all of it into out (kCanBufMax bytes); the buffer empty after. Returns the count.
int CanBufTake(CanBuf* b, char* out);
