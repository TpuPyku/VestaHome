// bootvid.h - the boot animation (the user 2026-12-23): an 800 x 480 MPEG-1 video file played by the stub while
// VestaHome loads behind it; decoded by pl_mpeg (third_party, MIT), no GStreamer (1-3 s to come up, at the boot).
#pragma once

enum { BV_WAIT, BV_SHOW, BV_SKIP, BV_END };

// The next frame (0: the first) at this time from the start: not due yet / decoded and shown / decoded only (the
// unit is behind - every 4th still shown, a picture never stands for long) / over: longer than capMs.
inline int BootVidStep(unsigned ms, int frame, double fps, unsigned capMs)
{
    if (ms >= capMs)
        return BV_END;
    double due = frame * 1000.0 / fps;
    if (ms < due)
        return BV_WAIT;
    return ms > due + 2000.0 / fps && frame % 4 ? BV_SKIP : BV_SHOW;
}

// The boot picture goes: VestaHome in sight - once the video is over; at once - the stock shell up or a fallback to it,
// a tap, 90 s.
inline bool BootPicGone(bool playing, bool vhUp, bool shell, bool tap, bool late)
{
    return shell || tap || late || (vhUp && !playing);
}

// Its colours: Y, Cb, Cr (BT.601, 16..235) to 0x00RRGGBB rows, top down; w and h even. sy, sc: the planes' strides.
void BootVidRgb(const unsigned char* y, const unsigned char* cb, const unsigned char* cr, int sy, int sc, int w, int h,
                unsigned* out, int stride);

struct BootVid;
typedef int (*BootVidRead)(void* user, unsigned char* buf, int cap);   // the file's next bytes; 0 - its end

BootVid* BootVidOpen(BootVidRead read, void* user);   // NULL: not a video of 800 x 480
double   BootVidFps(BootVid* v);
bool     BootVidNext(BootVid* v, unsigned* out);   // the next frame decoded, into out (NULL: not); false - no more
void     BootVidClose(BootVid* v);
