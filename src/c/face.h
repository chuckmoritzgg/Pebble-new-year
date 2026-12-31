#pragma once
#include "canvas.h"

// The static part of the watchface: one implementation per screen shape.
void face_load(void);
void face_unload(void);
// Drawn on the captured framebuffer, above the fireworks.
void face_draw_glyphs(const struct tm *now, GRect visible);
// Drawn with the normal graphics context, on top of everything.
void face_draw_hands(GContext *ctx, const struct tm *now, GRect bounds);
