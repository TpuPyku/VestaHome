// bootvid.cpp - the boot animation's decoder: pl_mpeg over a stream of the file's bytes (bootvid.h).
#include <stdio.h>
#include <stdlib.h>
#pragma warning(disable : 4018 4244 4305 4996)
#define PLM_BUFFER_DEFAULT_SIZE (256 * 1024)
#define PL_MPEG_IMPLEMENTATION
#include "../../third_party/pl_mpeg/pl_mpeg.h"
#include "bootvid.h"

enum { kW = 800, kH = 480, kPart = 64 * 1024 };

struct BootVid {
    plm_t*      plm;
    BootVidRead read;
    void*       user;
    unsigned char part[kPart];
};

static int           s_yy[256], s_rv[256], s_gu[256], s_gv[256], s_bu[256];
static unsigned char s_clamp[1024];   // -384 .. 639

static void Tables()
{
    for (int i = 0; i < 256; i++) {
        s_yy[i] = (int)((i - 16) * 1.16438 + (i < 16 ? -0.5 : 0.5));
        s_rv[i] = (int)((i - 128) * 1.59603 + (i < 128 ? -0.5 : 0.5));
        s_gu[i] = (int)((i - 128) * -0.39176 * 65536);
        s_gv[i] = (int)((i - 128) * -0.81297 * 65536) + 32768;
        s_bu[i] = (int)((i - 128) * 2.01723 + (i < 128 ? -0.5 : 0.5));
    }
    for (int i = 0; i < 1024; i++)
        s_clamp[i] = (unsigned char)(i < 384 ? 0 : i > 639 ? 255 : i - 384);
}

static inline unsigned Px(int y, int r, int g, int b)
{
    const unsigned char* c = s_clamp + 384;
    return (unsigned)c[y + r] << 16 | (unsigned)c[y + g] << 8 | c[y + b];
}

void BootVidRgb(const unsigned char* y, const unsigned char* cb, const unsigned char* cr, int sy, int sc, int w, int h,
                unsigned* out, int stride)
{
    if (!s_clamp[1023])
        Tables();
    for (int j = 0; j < h; j += 2) {
        const unsigned char *y0 = y + j * sy, *y1 = y0 + sy, *u = cb + j / 2 * sc, *v = cr + j / 2 * sc;
        unsigned *a = out + j * stride, *b = a + stride;
        for (int i = 0; i < w; i += 2, u++, v++) {
            int r = s_rv[*v], g = (s_gu[*u] + s_gv[*v]) >> 16, bl = s_bu[*u];
            a[i] = Px(s_yy[y0[i]], r, g, bl);
            a[i + 1] = Px(s_yy[y0[i + 1]], r, g, bl);
            b[i] = Px(s_yy[y1[i]], r, g, bl);
            b[i + 1] = Px(s_yy[y1[i + 1]], r, g, bl);
        }
    }
}

static void Load(plm_buffer_t* b, void* user)
{
    BootVid* v = (BootVid*)user;
    int n = v->read(v->user, v->part, kPart);
    if (n > 0)
        plm_buffer_write(b, v->part, n);
    else
        plm_buffer_signal_end(b);
}

BootVid* BootVidOpen(BootVidRead read, void* user)
{
    BootVid* v = (BootVid*)calloc(1, sizeof(BootVid));
    if (!v)
        return NULL;
    v->read = read;
    v->user = user;
    plm_buffer_t* b = plm_buffer_create_with_capacity(PLM_BUFFER_DEFAULT_SIZE);
    plm_buffer_set_load_callback(b, Load, v);
    v->plm = plm_create_with_buffer(b, TRUE);
    if (v->plm) {
        plm_set_audio_enabled(v->plm, FALSE);
        if (plm_get_width(v->plm) == kW && plm_get_height(v->plm) == kH && plm_get_framerate(v->plm) > 1)
            return v;
    }
    BootVidClose(v);
    return NULL;
}

double BootVidFps(BootVid* v) { return plm_get_framerate(v->plm); }

bool BootVidNext(BootVid* v, unsigned* out)
{
    plm_frame_t* f = plm_decode_video(v->plm);
    if (f && out)
        BootVidRgb(f->y.data, f->cb.data, f->cr.data, f->y.width, f->cb.width, kW, kH, out, kW);
    return f != NULL;
}

void BootVidClose(BootVid* v)
{
    if (v->plm)
        plm_destroy(v->plm);
    free(v);
}
