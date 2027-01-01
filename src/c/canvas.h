#pragma once
#include <pebble.h>

// Soft pixel drawing on the captured 64-colour framebuffer. On a dark
// background colours add up like light, on a light one they stain like ink.
// Channels are 0..255 and are ordered-dithered down to the display's 2 bits,
// which gives sparks smooth fades that plain palette colours cannot.

typedef struct {
  uint8_t r, g, b;
} Rgb;

typedef struct {
  uint8_t *data;  // NULL until loaded
} GlyphSheet;

void canvas_set_light(bool light);
bool canvas_is_light(void);

bool canvas_begin(GContext *ctx);
void canvas_end(GContext *ctx);

// Adds a soft dot at a position given in 1/16 pixel. level: 0..255+.
void canvas_splat(int x16, int y16, Rgb color, int level);
// Adds a radial glow that falls off to nothing at the radius.
void canvas_glow(int cx, int cy, int radius, Rgb color, int level);

void glyphs_load(GlyphSheet *sheet, uint32_t resource_id);
void glyphs_unload(GlyphSheet *sheet);
int glyph_advance(const GlyphSheet *sheet, int index);
// Ink box of a glyph relative to its pen position and cap-height line.
GRect glyph_box(const GlyphSheet *sheet, int index);
// Fills a rectangle with a solid colour.
void canvas_fill(GRect rect, Rgb color);
// Draws a glyph with a thin background outline so it stays legible over sparks.
void glyph_draw(const GlyphSheet *sheet, int index, int x, int y, Rgb color);
