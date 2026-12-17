// logoflat.h - a logo with transparency (a PNG with alpha: radio-browser.info's favicons) put onto a white plate and
// made smaller (a box filter by a whole factor) before it is kept: VestaHome's pictures (VestaCore vpic) take RGB only,
// a transparent part came out in its hidden colour (black, navy - the user 2026-12-17's internet radio logos). Pure.
#pragma once

// The whole factor that brings w x h within maxSide (1: as it is).
int  LfFactor(int w, int h, int maxSide);
// px: w x h pixels of ch bytes (2: grey and alpha, 4: RGBA) -> out: RGB, 3 bytes a pixel, ow x oh = w / f x h / f
// (1 at least) for f = LfFactor; out's room: ow * oh * 3.
void LfFlatten(const unsigned char* px, int w, int h, int ch, int maxSide, unsigned char* out, int* ow, int* oh);
