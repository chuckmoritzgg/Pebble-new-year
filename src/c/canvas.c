#include "canvas.h"

typedef struct {
  uint8_t *data;
  int16_t min_x, max_x;
} Row;

typedef struct __attribute__((packed)) {
  uint16_t offset;
  uint8_t w, h;
  int8_t dx, dy;
  uint8_t advance, pad;
} GlyphEntry;

static GBitmap *s_fb;
static bool s_light;
static Row s_rows[PBL_DISPLAY_HEIGHT];

// 4x4 Bayer matrix scaled to 0..84, just under one display level (85).
static const uint8_t s_bayer[4][4] = {
  { 2, 45, 13, 56 },
  { 66, 24, 77, 34 },
  { 18, 61, 8, 50 },
  { 82, 40, 72, 29 },
};

void canvas_set_light(bool light) {
  s_light = light;
}

bool canvas_is_light(void) {
  return s_light;
}

bool canvas_begin(GContext *ctx) {
  s_fb = graphics_capture_frame_buffer(ctx);
  if (!s_fb) return false;
  const int height = gbitmap_get_bounds(s_fb).size.h;
  for (int y = 0; y < PBL_DISPLAY_HEIGHT; y++) {
    if (y < height) {
      GBitmapDataRowInfo info = gbitmap_get_data_row_info(s_fb, y);
      s_rows[y] = (Row) { info.data, info.min_x, info.max_x };
    } else {
      s_rows[y] = (Row) { NULL, 0, -1 };
    }
  }
  return true;
}

void canvas_end(GContext *ctx) {
  graphics_release_frame_buffer(ctx, s_fb);
  s_fb = NULL;
}

static inline uint8_t *prv_pixel(int x, int y) {
  if (y < 0 || y >= PBL_DISPLAY_HEIGHT) return NULL;
  const Row *row = &s_rows[y];
  if (x < row->min_x || x > row->max_x) return NULL;
  return &row->data[x];
}

static inline int prv_channel(int old2, int amount, int threshold) {
  if (s_light) {
    const int v = old2 * 85 - amount + threshold;
    return v < 0 ? 0 : v / 85;
  }
  const int v = (old2 * 85 + amount + threshold) / 85;
  return v > 3 ? 3 : v;
}

// How much to add (dark) or take away (light) per channel to reach a colour.
static inline Rgb prv_amount(Rgb c) {
  return s_light ? (Rgb) { 255 - c.r, 255 - c.g, 255 - c.b } : c;
}

static void prv_apply(int x, int y, int r, int g, int b) {
  uint8_t *p = prv_pixel(x, y);
  if (!p) return;
  const int t = s_bayer[y & 3][x & 3];
  const uint8_t c = *p;
  *p = 0xC0 | (prv_channel((c >> 4) & 3, r, t) << 4)
            | (prv_channel((c >> 2) & 3, g, t) << 2)
            | prv_channel(c & 3, b, t);
}

void canvas_splat(int x16, int y16, Rgb color, int level) {
  if (level <= 0) return;
  color = prv_amount(color);
  const int x = x16 >> 4, y = y16 >> 4;
  const int fx = x16 & 15, fy = y16 & 15;
  const int weight[4] = { (16 - fx) * (16 - fy), fx * (16 - fy), (16 - fx) * fy, fx * fy };
  for (int i = 0; i < 4; i++) {
    const int k = (weight[i] * level) >> 8;
    if (k > 0) {
      prv_apply(x + (i & 1), y + (i >> 1),
                (color.r * k) >> 8, (color.g * k) >> 8, (color.b * k) >> 8);
    }
  }
}

void canvas_glow(int cx, int cy, int radius, Rgb color, int level) {
  const int r2 = radius * radius;
  color = prv_amount(color);
  for (int dy = -radius; dy <= radius; dy++) {
    for (int dx = -radius; dx <= radius; dx++) {
      const int d2 = dx * dx + dy * dy;
      if (d2 >= r2) continue;
      const int f = ((r2 - d2) << 8) / r2;
      const int k = (((f * f) >> 8) * level) >> 8;
      if (k > 0) {
        prv_apply(cx + dx, cy + dy, (color.r * k) >> 8, (color.g * k) >> 8, (color.b * k) >> 8);
      }
    }
  }
}

void glyphs_load(GlyphSheet *sheet, uint32_t resource_id) {
  ResHandle handle = resource_get_handle(resource_id);
  const size_t size = resource_size(handle);
  sheet->data = malloc(size);
  if (sheet->data && resource_load(handle, sheet->data, size) != size) glyphs_unload(sheet);
}

void glyphs_unload(GlyphSheet *sheet) {
  free(sheet->data);
  sheet->data = NULL;
}

static const GlyphEntry *prv_entry(const GlyphSheet *sheet, int index) {
  return (const GlyphEntry *)(sheet->data + 2) + index;
}

int glyph_advance(const GlyphSheet *sheet, int index) {
  return sheet->data && index >= 0 ? prv_entry(sheet, index)->advance : 0;
}

GRect glyph_box(const GlyphSheet *sheet, int index) {
  if (!sheet->data) return GRectZero;
  const GlyphEntry *e = prv_entry(sheet, index);
  return GRect(e->dx, e->dy, e->w, e->h);
}

static inline int prv_mix(int old2, int target, int a) {
  return (old2 * (3 - a) + target * a + 1) / 3;
}

static void prv_blit(const GlyphSheet *sheet, const GlyphEntry *e, int x, int y, Rgb color) {
  const uint8_t *src = sheet->data + e->offset;
  const int stride = (e->w + 3) / 4;
  const int r = color.r / 85, g = color.g / 85, b = color.b / 85;
  for (int j = 0; j < e->h; j++, src += stride) {
    for (int i = 0; i < e->w; i++) {
      const int a = (src[i >> 2] >> ((i & 3) * 2)) & 3;
      uint8_t *p = a ? prv_pixel(x + i, y + j) : NULL;
      if (!p) continue;
      const uint8_t c = *p;
      *p = 0xC0 | (prv_mix((c >> 4) & 3, r, a) << 4)
                | (prv_mix((c >> 2) & 3, g, a) << 2)
                | prv_mix(c & 3, b, a);
    }
  }
}

void canvas_fill(GRect rect, Rgb color) {
  const uint8_t c = GColorFromRGB(color.r, color.g, color.b).argb;
  for (int y = rect.origin.y; y < rect.origin.y + rect.size.h; y++) {
    for (int x = rect.origin.x; x < rect.origin.x + rect.size.w; x++) {
      uint8_t *p = prv_pixel(x, y);
      if (p) *p = c;
    }
  }
}

void glyph_draw(const GlyphSheet *sheet, int index, int x, int y, Rgb color) {
  if (!sheet->data || index < 0) return;
  const uint8_t back = s_light ? 255 : 0;
  static const int8_t outline[4][2] = { { -2, 0 }, { 2, 0 }, { 0, -2 }, { 0, 2 } };
  const GlyphEntry *e = prv_entry(sheet, index);
  x += e->dx;
  y += e->dy;
  for (int i = 0; i < 4; i++) {
    prv_blit(sheet, e, x + outline[i][0], y + outline[i][1], (Rgb) { back, back, back });
  }
  prv_blit(sheet, e, x, y, color);
}
