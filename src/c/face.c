#include "face.h"

#include "complications.h"
#include "settings.h"

#define CAP 12       // height of complication text and icons
#define LARGE 82     // height of the large digits
#define LINE_GAP 10  // between hours and minutes

typedef struct {
  Rgb hours, minutes, value, label;
  GColor background, facet_lit, facet_shade, pin;
} Palette;

static Palette s_palette;
static GlyphSheet s_caps, s_icons, s_numerals, s_large;
#if defined(PBL_RECT)
static GlyphSheet s_small;  // for the space left by Timeline Quick View
#endif

void face_load(void) {
  glyphs_load(&s_caps, RESOURCE_ID_CAPS);
  glyphs_load(&s_icons, RESOURCE_ID_ICONS);
  face_apply_settings();
}

static void prv_unload_time(void) {
  glyphs_unload(&s_numerals);
  glyphs_unload(&s_large);
#if defined(PBL_RECT)
  glyphs_unload(&s_small);
#endif
}

void face_unload(void) {
  prv_unload_time();
  glyphs_unload(&s_icons);
  glyphs_unload(&s_caps);
}

void face_apply_settings(void) {
  const bool light = g_settings.theme == THEME_LIGHT;
  canvas_set_light(light);
  s_palette = light ? (Palette) {
    .hours = { 0, 0, 0 },
    .minutes = { 170, 85, 0 },
    .value = { 0, 0, 0 },
    .label = { 170, 85, 0 },
    .background = GColorWhite,
    .facet_lit = GColorWindsorTan,
    .facet_shade = GColorBlack,
    .pin = GColorBlack,
  } : (Palette) {
    .hours = { 255, 255, 255 },
    .minutes = { 255, 255, 170 },
    .value = { 255, 255, 170 },
    .label = { 170, 170, 85 },
    .background = GColorBlack,
    .facet_lit = GColorWhite,
    .facet_shade = GColorBrass,
    .pin = GColorPastelYellow,
  };

  prv_unload_time();
  if (g_settings.dial == DIAL_ANALOG) {
    glyphs_load(&s_numerals, RESOURCE_ID_NUMERALS);
  } else {
    glyphs_load(&s_large, RESOURCE_ID_DIGITS_LARGE);
#if defined(PBL_RECT)
    glyphs_load(&s_small, RESOURCE_ID_DIGITS_SMALL);
#endif
  }
}

GColor face_background(void) {
  return s_palette.background;
}

// ---- Complications -------------------------------------------------------

#define TRACKING 1
#define SPACE 6
#define STACK_WIDTH 62

// Decodes the next character of a UTF-8 text and moves past it.
static int prv_next_char(const char **text) {
  const uint8_t *p = (const uint8_t *)*text;
  int c = *p++;
  int more = c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
  if (more) c &= more == 2 ? 0x0f : 0x1f;
  while (more-- && (*p & 0xc0) == 0x80) c = (c << 6) | (*p++ & 0x3f);
  *text = (const char *)p;
  return c;
}

// Position in resources/data/caps.bin, -1 for a space or an unknown character.
static int prv_caps_index(int c) {
  static const uint16_t symbols[] = { '%', '.', 0xb0, '-', ':', '/', ',', '+', '$', 0x20ac,
                                      0xa3, '&', '\'', '(', ')' };
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
  for (unsigned i = 0; i < ARRAY_LENGTH(symbols); i++) {
    if (symbols[i] == c) return 36 + i;
  }
  return -1;
}

static int prv_caps_advance(int index) {
  return (index < 0 ? SPACE - 2 : glyph_advance(&s_caps, index)) + TRACKING;
}

static int prv_caps_width(const char *text) {
  int width = -TRACKING;
  while (*text) width += prv_caps_advance(prv_caps_index(prv_next_char(&text)));
  return width > 0 ? width : 0;
}

static void prv_draw_caps(const char *text, int x, int y, Rgb color) {
  while (*text) {
    const int i = prv_caps_index(prv_next_char(&text));
    glyph_draw(&s_caps, i, x, y, color);
    x += prv_caps_advance(i);
  }
}

// Copies a text, shortened to end in a full stop if it is wider than max.
static void prv_fit(const char *text, int max, char *out, size_t size) {
  strncpy(out, text, size - 2);
  out[size - 2] = '\0';
  if (prv_caps_width(out) <= max) return;
  size_t length = strlen(out);
  do {
    do {
      length--;
    } while (length > 1 && ((uint8_t)out[length] & 0xc0) == 0x80);  // whole characters only
    out[length] = '.';
    out[length + 1] = '\0';
  } while (length > 1 && prv_caps_width(out) > max);
}

static int prv_head_width(const Complication *c) {
  return c->icon == ICON_NONE ? prv_caps_width(c->label) : glyph_advance(&s_icons, c->icon);
}

static void prv_draw_head(const Complication *c, int x, int y) {
  if (c->icon == ICON_NONE) {
    prv_draw_caps(c->label, x, y, s_palette.label);
    return;
  }
  glyph_draw(&s_icons, c->icon, x, y, s_palette.label);
  if (c->icon == ICON_BATTERY) {
    canvas_fill(GRect(x + 2, y + 4, (c->percent + 5) / 10, 4), s_palette.label);
  }
}

// align: -1 = x is the left edge, 0 = centre, 1 = right edge.
static int prv_left(int x, int width, int align) {
  return align < 0 ? x : align > 0 ? x - width : x - width / 2;
}

// Icon or label beside the value, in at most max pixels.
static void prv_draw_inline(const Complication *c, int x, int y, int align, bool roomy, int max) {
  if (!c->visible) return;
  const bool suffix = roomy && c->suffix[0];
  char text[sizeof(c->value) + 2];
  const int head = prv_head_width(c);
  prv_fit(c->value, max - head - SPACE, text, sizeof(text));
  const int value = prv_caps_width(text);
  const int width = head + SPACE + value + (suffix ? SPACE + prv_caps_width(c->suffix) : 0);
  x = prv_left(x, width, align);
  prv_draw_head(c, x, y);
  prv_draw_caps(text, x + head + SPACE, y, s_palette.value);
  if (suffix) prv_draw_caps(c->suffix, x + head + SPACE + value + SPACE, y, s_palette.label);
}

// Icon or label above the value.
static void prv_draw_stacked(const Complication *c, int x, int y, int align) {
  if (!c->visible) return;
  prv_draw_head(c, prv_left(x, prv_head_width(c), align), y);
  char text[sizeof(c->value) + 2];
  prv_fit(c->value, STACK_WIDTH, text, sizeof(text));
  prv_draw_caps(text, prv_left(x, prv_caps_width(text), align), y + CAP + 4, s_palette.value);
}

#define STACK_HEIGHT (2 * CAP + 4)

// ---- Analog --------------------------------------------------------------

static int32_t prv_hour_angle(const struct tm *now) {
  return TRIG_MAX_ANGLE * ((now->tm_hour % 12) * 60 + now->tm_min) / 720;
}

static int32_t prv_minute_angle(const struct tm *now) {
  return TRIG_MAX_ANGLE * now->tm_min / 60;
}

static int prv_dial_radius(GRect visible) {
#if defined(PBL_ROUND)
  return visible.size.w / 2;
#else
  const int r = visible.size.w / 2 - 3;
  return visible.size.h / 2 < r ? visible.size.h / 2 : r;
#endif
}

static int prv_numeral_radius(int dial_radius) {
  return dial_radius - PBL_IF_ROUND_ELSE(29, 24);
}

#if defined(PBL_ROUND)
// How close the nearer hand points to a direction, as a cosine.
static int32_t prv_crowding(const struct tm *now, int32_t direction) {
  const int32_t h = cos_lookup(prv_hour_angle(now) - direction);
  const int32_t m = cos_lookup(prv_minute_angle(now) - direction);
  return h > m ? h : m;
}
#endif

static void prv_draw_analog_complications(const struct tm *now, GRect visible) {
#if defined(PBL_ROUND)
  const GPoint c = grect_center_point(&visible);
  const Complication *top = complication_in_slot(0), *bottom = complication_in_slot(2);
  // A lone top or bottom complication swaps sides while a hand covers it.
  if (top->visible != bottom->visible) {
    const int32_t home = top->visible ? 0 : TRIG_MAX_ANGLE / 2;
    const int32_t crowd = prv_crowding(now, home);
    if (crowd > TRIG_MAX_RATIO * 6 / 10 &&
        prv_crowding(now, TRIG_MAX_ANGLE / 2 - home) < crowd) {
      const Complication *swap = top;
      top = bottom;
      bottom = swap;
    }
  }
  prv_draw_inline(top, c.x, c.y - 42 - CAP, 0, false, 100);
  prv_draw_inline(bottom, c.x, c.y + 42, 0, false, 100);
  prv_draw_stacked(complication_in_slot(1), c.x + 51, c.y - STACK_HEIGHT / 2, 0);
  prv_draw_stacked(complication_in_slot(3), c.x - 51, c.y - STACK_HEIGHT / 2, 0);
#else
  // The corners outside the dial.
  const int right = visible.size.w - 5, bottom = visible.size.h - 5 - STACK_HEIGHT;
  prv_draw_stacked(complication_in_slot(0), 5, 5, -1);
  prv_draw_stacked(complication_in_slot(1), right, 5, 1);
  prv_draw_stacked(complication_in_slot(2), 5, bottom, -1);
  prv_draw_stacked(complication_in_slot(3), right, bottom, 1);
#endif
}

static void prv_draw_dial(GRect visible) {
  const GPoint c = grect_center_point(&visible);
  const int radius = prv_dial_radius(visible);
  const int track = radius - 6, ring = prv_numeral_radius(radius);

  for (int i = 0; i < 60; i++) {
    const int32_t a = TRIG_MAX_ANGLE * i / 60;
    const int x16 = c.x * 16 - 8 + sin_lookup(a) * track * 16 / TRIG_MAX_RATIO;
    const int y16 = c.y * 16 - 8 - cos_lookup(a) * track * 16 / TRIG_MAX_RATIO;
    if (i % 5) {
      canvas_splat(x16, y16, s_palette.hours, 900);
    } else {
      for (int k = 0; k < 4; k++) {
        canvas_splat(x16 + ((k & 1) ? 8 : -8), y16 + ((k & 2) ? 8 : -8), s_palette.label, 700);
      }
    }
  }

  for (int n = 1; n <= 12; n++) {
    const int32_t a = TRIG_MAX_ANGLE * n / 12;
    const GRect box = glyph_box(&s_numerals, n - 1);
    const int x = c.x + sin_lookup(a) * ring / TRIG_MAX_RATIO;
    const int y = c.y - cos_lookup(a) * ring / TRIG_MAX_RATIO;
    glyph_draw(&s_numerals, n - 1, x - box.origin.x - box.size.w / 2,
               y - box.origin.y - box.size.h / 2, s_palette.hours);
  }
}

static GPoint prv_polar(GPoint c, int32_t angle, int along, int across) {
  const int32_t s = sin_lookup(angle), k = cos_lookup(angle);
  return GPoint(c.x + (s * along + k * across) / TRIG_MAX_RATIO,
                c.y + (s * across - k * along) / TRIG_MAX_RATIO);
}

// Dauphine hand: two facets that meet on the centre line, so it looks bevelled.
static void prv_draw_hand(GContext *ctx, GPoint c, int32_t angle, int length, int width,
                          int waist) {
  GPoint facets[2][3];
  GPath paths[2];
  for (int i = 0; i < 2; i++) {
    facets[i][0] = c;
    facets[i][1] = prv_polar(c, angle, waist, i ? width : -width);
    facets[i][2] = prv_polar(c, angle, length, 0);
    paths[i] = (GPath) { .num_points = 3, .points = facets[i] };
  }
  graphics_context_set_stroke_color(ctx, s_palette.background);
  graphics_context_set_stroke_width(ctx, 3);
  gpath_draw_outline(ctx, &paths[0]);
  gpath_draw_outline(ctx, &paths[1]);

  // The facet that faces the light at the upper left is the bright one.
  const bool left_lit = (angle + TRIG_MAX_ANGLE / 8) % TRIG_MAX_ANGLE < TRIG_MAX_ANGLE / 2;
  for (int i = 0; i < 2; i++) {
    graphics_context_set_fill_color(ctx, (i == 0) == left_lit ? s_palette.facet_lit
                                                              : s_palette.facet_shade);
    gpath_draw_filled(ctx, &paths[i]);
  }
  // Close the hairline gap between the facets.
  graphics_context_set_stroke_color(ctx, s_palette.facet_shade);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, c, prv_polar(c, angle, length - 4, 0));
}

void face_draw_hands(GContext *ctx, const struct tm *now, GRect visible) {
  if (g_settings.dial != DIAL_ANALOG) return;
  const GPoint c = grect_center_point(&visible);
  const int ring = prv_numeral_radius(prv_dial_radius(visible));
  graphics_context_set_antialiased(ctx, true);
  prv_draw_hand(ctx, c, prv_hour_angle(now), ring * 60 / 101, PBL_IF_ROUND_ELSE(8, 7),
                ring * 17 / 101);
  prv_draw_hand(ctx, c, prv_minute_angle(now), ring * 87 / 101, PBL_IF_ROUND_ELSE(6, 5),
                ring * 22 / 101);
  graphics_context_set_fill_color(ctx, s_palette.background);
  graphics_fill_circle(ctx, c, 6);
  graphics_context_set_fill_color(ctx, s_palette.pin);
  graphics_fill_circle(ctx, c, 5);
}

// ---- Digital -------------------------------------------------------------

// Two digits, centred on cx by their ink.
static void prv_draw_pair(const GlyphSheet *sheet, int value, bool pad, int cx, int y, Rgb color) {
  const int tens = value / 10, ones = value % 10;
  const GRect last = glyph_box(sheet, ones);
  if (!tens && !pad) {
    glyph_draw(sheet, ones, cx - last.origin.x - last.size.w / 2, y, color);
    return;
  }
  const GRect first = glyph_box(sheet, tens);
  const int step = glyph_advance(sheet, tens);
  const int width = step + last.origin.x + last.size.w - first.origin.x;
  const int x = cx - width / 2 - first.origin.x;
  glyph_draw(sheet, tens, x, y, color);
  glyph_draw(sheet, ones, x + step, y, color);
}

static void prv_draw_stacked_time(int hour, bool pad, int minute, int cx, int y) {
  prv_draw_pair(&s_large, hour, pad, cx, y, s_palette.hours);
  prv_draw_pair(&s_large, minute, true, cx, y + LARGE + LINE_GAP, s_palette.minutes);
}

#if defined(PBL_RECT)
// Two complications at the edges, or a single one in the centre.
static void prv_draw_row(const Complication *l, const Complication *r, int width, int y) {
  if (l->visible && r->visible) {
    prv_draw_inline(l, 12, y, -1, false, width / 2 - 16);
    prv_draw_inline(r, width - 12, y, 1, false, width / 2 - 16);
  } else {
    prv_draw_inline(l->visible ? l : r, width / 2, y, 0, true, width - 24);
  }
}
#endif

static void prv_draw_digital(const struct tm *now, GRect visible) {
  const bool h24 = clock_is_24h_style();
  const int hour = h24 ? now->tm_hour : (now->tm_hour + 11) % 12 + 1;
  const int cx = visible.size.w / 2;
#if defined(PBL_ROUND)
  const int cy = visible.size.h / 2;
  prv_draw_stacked_time(hour, h24, now->tm_min, cx, cy - LARGE - LINE_GAP / 2);
  prv_draw_inline(complication_in_slot(0), cx, cy - 110, 0, true, 120);
  prv_draw_inline(complication_in_slot(2), cx, cy + 110 - CAP, 0, true, 120);
  prv_draw_stacked(complication_in_slot(1), visible.size.w - 33, cy - STACK_HEIGHT / 2, 0);
  prv_draw_stacked(complication_in_slot(3), 33, cy - STACK_HEIGHT / 2, 0);
#else
  const Complication *c[SLOT_COUNT];
  for (int i = 0; i < SLOT_COUNT; i++) c[i] = complication_in_slot(i);
  const int above = c[0]->visible || c[1]->visible;
  const int below = c[2]->visible || c[3]->visible;
  const bool full = visible.size.h >= PBL_DISPLAY_HEIGHT;
  // Quick View covers the bottom: the time moves to one line of small digits.
  const int time_height = full ? 2 * LARGE + LINE_GAP : 52;
  const int gap = (visible.size.h - time_height - CAP * (above + below)) / (above + below + 2);
  int y = gap;
  if (above) {
    prv_draw_row(c[0], c[1], visible.size.w, y);
    y += CAP + gap;
  }
  if (full) {
    prv_draw_stacked_time(hour, h24, now->tm_min, cx, y);
  } else {
    prv_draw_pair(&s_small, hour, h24, cx - 49, y, s_palette.hours);
    prv_draw_pair(&s_small, now->tm_min, true, cx + 49, y, s_palette.minutes);
  }
  y += time_height + gap;
  if (below) prv_draw_row(c[2], c[3], visible.size.w, y);
#endif
}

void face_draw_glyphs(const struct tm *now, GRect visible) {
  if (g_settings.dial == DIAL_ANALOG) {
    prv_draw_dial(visible);
    prv_draw_analog_complications(now, visible);
  } else {
    prv_draw_digital(now, visible);
  }
}
