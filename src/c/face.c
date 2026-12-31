#include "face.h"

static const Rgb IVORY = { 255, 255, 255 };
static const Rgb CHAMPAGNE = { 255, 255, 170 };
static const Rgb BRASS = { 170, 170, 85 };

static GlyphSheet s_caps;

static int prv_caps_index(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
  return -1;
}

// Letterspaced small capitals, centred on cx.
static void prv_draw_caps(const char *text, int cx, int y, Rgb color) {
  const int tracking = 2, space = 6;
  int width = -tracking;
  for (const char *c = text; *c; c++) {
    const int i = prv_caps_index(*c);
    width += (i < 0 ? space : glyph_advance(&s_caps, i)) + tracking;
  }
  int x = cx - width / 2;
  for (const char *c = text; *c; c++) {
    const int i = prv_caps_index(*c);
    if (i >= 0) glyph_draw(&s_caps, i, x, y, color);
    x += (i < 0 ? space : glyph_advance(&s_caps, i)) + tracking;
  }
}

static const char *const s_days[] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };

#if defined(PBL_ROUND)

#define NUMERAL_RADIUS 101
#define TRACK_RADIUS 124

static GlyphSheet s_numerals;

// Dauphine hands, one facet per half so they look bevelled. Points up.
#define HAND(name, tail, width, waist, length)                                          \
  static GPoint name##_l[] = { { 0, tail }, { -(width), -(waist) }, { 0, -(length) } }; \
  static GPoint name##_r[] = { { 0, tail }, { width, -(waist) }, { 0, -(length) } };    \
  static GPath name##_path_l = { .num_points = 3, .points = name##_l };                 \
  static GPath name##_path_r = { .num_points = 3, .points = name##_r };

HAND(s_hour, 0, 8, 17, 60)
HAND(s_minute, 0, 6, 22, 87)

void face_load(void) {
  glyphs_load(&s_caps, RESOURCE_ID_CAPS);
  glyphs_load(&s_numerals, RESOURCE_ID_NUMERALS);
}

void face_unload(void) {
  glyphs_unload(&s_numerals);
  glyphs_unload(&s_caps);
}

static int32_t prv_hour_angle(const struct tm *now) {
  return TRIG_MAX_ANGLE * ((now->tm_hour % 12) * 60 + now->tm_min) / 720;
}

static int32_t prv_minute_angle(const struct tm *now) {
  return TRIG_MAX_ANGLE * now->tm_min / 60;
}

// How close the nearer hand points to a direction, as a cosine.
static int32_t prv_crowding(const struct tm *now, int32_t direction) {
  const int32_t h = cos_lookup(prv_hour_angle(now) - direction);
  const int32_t m = cos_lookup(prv_minute_angle(now) - direction);
  return h > m ? h : m;
}

void face_draw_glyphs(const struct tm *now, GRect visible) {
  const GPoint c = grect_center_point(&visible);

  for (int i = 0; i < 60; i++) {
    const int32_t a = TRIG_MAX_ANGLE * i / 60;
    const int x16 = c.x * 16 - 8 + sin_lookup(a) * TRACK_RADIUS * 16 / TRIG_MAX_RATIO;
    const int y16 = c.y * 16 - 8 - cos_lookup(a) * TRACK_RADIUS * 16 / TRIG_MAX_RATIO;
    if (i % 5) {
      canvas_splat(x16, y16, IVORY, 900);
    } else {
      for (int k = 0; k < 4; k++) {
        canvas_splat(x16 + ((k & 1) ? 8 : -8), y16 + ((k & 2) ? 8 : -8), BRASS, 700);
      }
    }
  }

  for (int n = 1; n <= 12; n++) {
    const int32_t a = TRIG_MAX_ANGLE * n / 12;
    const GRect box = glyph_box(&s_numerals, n - 1);
    const int x = c.x + sin_lookup(a) * NUMERAL_RADIUS / TRIG_MAX_RATIO;
    const int y = c.y - cos_lookup(a) * NUMERAL_RADIUS / TRIG_MAX_RATIO;
    glyph_draw(&s_numerals, n - 1, x - box.origin.x - box.size.w / 2,
               y - box.origin.y - box.size.h / 2, IVORY);
  }

  char date[8];
  snprintf(date, sizeof(date), "%s %d", s_days[now->tm_wday], now->tm_mday);
  // The date sits below the centre, or above it while a hand is in the way.
  const int32_t clear = TRIG_MAX_RATIO * 6 / 10;
  const int32_t below = prv_crowding(now, TRIG_MAX_ANGLE / 2);
  const bool above = below > clear && prv_crowding(now, 0) < below;
  prv_draw_caps(date, c.x, above ? c.y - 54 : c.y + 42, CHAMPAGNE);
}

static void prv_draw_hand(GContext *ctx, GPath *l, GPath *r, GPoint c, int32_t angle) {
  GPath *halves[] = { l, r };
  for (int i = 0; i < 2; i++) {
    gpath_rotate_to(halves[i], angle);
    gpath_move_to(halves[i], c);
    graphics_context_set_stroke_color(ctx, GColorBlack);
    graphics_context_set_stroke_width(ctx, 3);
    gpath_draw_outline(ctx, halves[i]);
  }
  // The facet that faces the light at the upper left is the bright one.
  const int32_t a = (angle + TRIG_MAX_ANGLE / 8) % TRIG_MAX_ANGLE;
  const bool left_lit = a < TRIG_MAX_ANGLE / 2;
  for (int i = 0; i < 2; i++) {
    graphics_context_set_fill_color(ctx, (i == 0) == left_lit ? GColorWhite : GColorBrass);
    gpath_draw_filled(ctx, halves[i]);
  }
  // Close the hairline gap between the facets.
  const int length = -l->points[2].y - 4;
  const GPoint tip = GPoint(c.x + sin_lookup(angle) * length / TRIG_MAX_RATIO,
                            c.y - cos_lookup(angle) * length / TRIG_MAX_RATIO);
  graphics_context_set_stroke_color(ctx, GColorBrass);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, c, tip);
}

void face_draw_hands(GContext *ctx, const struct tm *now, GRect bounds) {
  const GPoint c = grect_center_point(&bounds);
  graphics_context_set_antialiased(ctx, true);
  prv_draw_hand(ctx, &s_hour_path_l, &s_hour_path_r, c, prv_hour_angle(now));
  prv_draw_hand(ctx, &s_minute_path_l, &s_minute_path_r, c, prv_minute_angle(now));
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_circle(ctx, c, 6);
  graphics_context_set_fill_color(ctx, GColorPastelYellow);
  graphics_fill_circle(ctx, c, 5);
}

#else

#define FULL_HEIGHT 228

static const char *const s_months[] = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                        "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };
static GlyphSheet s_large, s_small;

void face_load(void) {
  glyphs_load(&s_caps, RESOURCE_ID_CAPS);
  glyphs_load(&s_large, RESOURCE_ID_DIGITS_LARGE);
  glyphs_load(&s_small, RESOURCE_ID_DIGITS_SMALL);
}

void face_unload(void) {
  glyphs_unload(&s_small);
  glyphs_unload(&s_large);
  glyphs_unload(&s_caps);
}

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

void face_draw_glyphs(const struct tm *now, GRect visible) {
  const bool h24 = clock_is_24h_style();
  const int hour = h24 ? now->tm_hour : (now->tm_hour + 11) % 12 + 1;
  const int cx = visible.size.w / 2;
  char date[16];
  snprintf(date, sizeof(date), "%s %d %s", s_days[now->tm_wday], now->tm_mday,
           s_months[now->tm_mon]);

  if (visible.size.h >= FULL_HEIGHT) {
    prv_draw_pair(&s_large, hour, h24, cx, 14, IVORY);
    prv_draw_pair(&s_large, now->tm_min, true, cx, 107, CHAMPAGNE);
    prv_draw_caps(date, cx, 204, BRASS);
  } else {
    // Timeline Quick View covers the bottom: put the time on one line.
    const int top = (visible.size.h - 52 - 14 - 12) / 2;
    prv_draw_pair(&s_small, hour, h24, cx - 49, top, IVORY);
    prv_draw_pair(&s_small, now->tm_min, true, cx + 49, top, CHAMPAGNE);
    prv_draw_caps(date, cx, top + 52 + 14, BRASS);
  }
}

void face_draw_hands(GContext *ctx, const struct tm *now, GRect bounds) {}

#endif
