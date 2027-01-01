#pragma once
#include "canvas.h"

// Everything except the fireworks: time, dial and complications.
void face_load(void);
void face_unload(void);
// Applies the theme and dial from the settings.
void face_apply_settings(void);
GColor face_background(void);
// Drawn on the captured framebuffer, above the fireworks.
void face_draw_glyphs(const struct tm *now, GRect visible);
// Drawn with the normal graphics context, on top of everything.
void face_draw_hands(GContext *ctx, const struct tm *now, GRect visible);
