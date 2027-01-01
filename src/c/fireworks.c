#include "fireworks.h"

#define SHELLS 5
#define SPARKS 72
#define RISE_MS 650
#define EASE_STEPS 64

typedef enum { PEONY, RING, CHRYSANTHEMUM, WILLOW, KIND_COUNT } Kind;

typedef struct {
  int launch;             // ms into the show
  int life;               // ms from burst to darkness
  int x, y;               // burst centre, px
  int from_x, from_y;     // launch point, px
  int radius;             // px
  int gravity;            // px dropped over the whole life
  int trail;              // dots drawn behind each spark
  Rgb core, tip;
  int16_t dir[SPARKS][2]; // unit-sphere projection, 256 = 1.0
} Shell;

static Shell s_shells[SHELLS];
static uint16_t s_ease[EASE_STEPS + 2];  // drag curve, 0..1024
static int s_last_theme = -1;

static const Rgb GOLD = { 255, 176, 64 };
static const Rgb WHITE = { 255, 255, 255 };
// Colours of the current show, adapted to the background.
static Rgb s_gold, s_hot;

// Three colours that look good together; one theme per show.
static const Rgb s_themes[][3] = {
  { { 255, 40, 60 }, { 255, 170, 50 }, { 255, 225, 170 } },   // ruby, amber, champagne
  { { 40, 130, 255 }, { 60, 255, 220 }, { 215, 235, 255 } },  // sapphire, aqua, ice
  { { 170, 60, 255 }, { 255, 70, 170 }, { 255, 180, 90 } },   // violet, rose, apricot
  { { 40, 255, 100 }, { 255, 200, 60 }, { 70, 200, 255 } },   // emerald, gold, sky
  { { 255, 70, 130 }, { 80, 120, 255 }, { 255, 235, 200 } },  // rose, cobalt, pearl
};

// Pale sparks would vanish on a light background, so use deep versions there.
static Rgb prv_adapt(Rgb c) {
  if (!canvas_is_light()) return c;
  int low = c.r < c.g ? c.r : c.g, high = c.r > c.g ? c.r : c.g;
  if (c.b < low) low = c.b;
  if (c.b > high) high = c.b;
  if (high == low) return (Rgb) { 85, 85, 85 };
  return (Rgb) {
    (c.r - low) * 225 / (high - low),
    (c.g - low) * 170 / (high - low),
    (c.b - low) * 225 / (high - low),
  };
}

static int prv_rand(int lo, int hi) {
  return lo + rand() % (hi - lo + 1);
}

static int prv_isqrt(int v) {
  int r = 0;
  while ((r + 1) * (r + 1) <= v) r++;
  return r;
}

void fireworks_init(void) {
  srand(time(NULL));
  // 1 - exp(-3.2 u), normalised to end at 1024.
  int32_t left = 1 << 20;
  for (int i = 0; i < EASE_STEPS + 2; i++) {
    s_ease[i] = (uint16_t)((((1 << 20) - left) / 1024) * 1000 / 959);
    left = (left / 1000) * 951;
  }
}

static int prv_ease(int u) {  // u: 0..1024
  if (u >= 1024) return s_ease[EASE_STEPS];
  const int i = u >> 4, f = u & 15;
  return s_ease[i] + (((s_ease[i + 1] - s_ease[i]) * f) >> 4);
}

static void prv_shape(Shell *s, Kind kind) {
  const int spin = rand() % TRIG_MAX_ANGLE;
  const int tilt = prv_rand(90, 230);  // how open a ring appears
  const int lean = rand() % TRIG_MAX_ANGLE;
  for (int i = 0; i < SPARKS; i++) {
    int32_t x, y;
    if (kind == RING && i < SPARKS * 2 / 3) {
      const int32_t a = i * TRIG_MAX_ANGLE / (SPARKS * 2 / 3);
      const int32_t u = cos_lookup(a) * 256 / TRIG_MAX_RATIO;
      const int32_t v = sin_lookup(a) * tilt / TRIG_MAX_RATIO;
      x = (u * cos_lookup(lean) - v * sin_lookup(lean)) / TRIG_MAX_RATIO;
      y = (u * sin_lookup(lean) + v * cos_lookup(lean)) / TRIG_MAX_RATIO;
    } else {
      // Fibonacci sphere seen from the front: even, orderly spacing.
      const int z = 256 - (2 * i + 1) * 256 / SPARKS;
      int r = prv_isqrt(65536 - z * z);
      if (kind == RING) r = r * 2 / 5;  // small pistil inside the ring
      const int32_t a = (int32_t)(((int64_t)i * 25033 + spin) % TRIG_MAX_ANGLE);  // golden angle
      r = r * prv_rand(93, 104) / 100;
      x = cos_lookup(a) * r / TRIG_MAX_RATIO;
      y = sin_lookup(a) * r / TRIG_MAX_RATIO;
    }
    s->dir[i][0] = x;
    s->dir[i][1] = y;
  }
}

void fireworks_start(GSize size) {
  int theme;
  do {
    theme = rand() % ARRAY_LENGTH(s_themes);
  } while (theme == s_last_theme);
  s_last_theme = theme;

  s_gold = prv_adapt(GOLD);
  s_hot = prv_adapt(WHITE);

  static const int16_t launch[SHELLS] = { 0, 620, 1150, 1900, 2350 };
  const int first_kind = rand() % KIND_COUNT;
  const int side = (rand() & 1) ? 1 : -1;
  const int unit = size.w < size.h ? size.w : size.h;

  for (int i = 0; i < SHELLS; i++) {
    Shell *s = &s_shells[i];
    const Kind kind = (first_kind + i) % KIND_COUNT;
    s->launch = launch[i] + prv_rand(0, 160);
    // Alternate sides; the last shell opens large near the middle.
    const bool finale = i == SHELLS - 1;
    const int dx = finale ? prv_rand(-6, 6) : side * ((i & 1) ? 1 : -1) * prv_rand(14, 27);
    s->x = size.w / 2 + dx * unit / 100;
    s->y = size.h * (finale ? prv_rand(36, 42) : prv_rand(24, 50)) / 100;
    s->from_x = size.w / 2 + (s->x - size.w / 2) / 3;
    s->from_y = size.h + 4;
    s->radius = unit * (finale ? 50 : prv_rand(31, 41)) / 100;
    s->life = 1900;
    s->gravity = unit * 9 / 100;
    s->trail = 3;
    s->core = s_themes[theme][i % 3];
    s->tip = s_themes[theme][(i + 1) % 3];
    if (kind == CHRYSANTHEMUM) {
      s->trail = 7;
    } else if (kind == WILLOW) {
      s->trail = 9;
      s->life = 2500;
      s->gravity = unit * 26 / 100;
      s->core = (Rgb) { 255, 215, 130 };
      s->tip = GOLD;
    }
    prv_shape(s, kind);
  }
}

bool fireworks_finished(int ms) {
  for (int i = 0; i < SHELLS; i++) {
    if (ms < s_shells[i].launch + RISE_MS + s_shells[i].life) return false;
  }
  return true;
}

static Rgb prv_lerp(Rgb a, Rgb b, int t) {  // t: 0..256
  return (Rgb) {
    a.r + (((b.r - a.r) * t) >> 8),
    a.g + (((b.g - a.g) * t) >> 8),
    a.b + (((b.b - a.b) * t) >> 8),
  };
}

static void prv_draw_rise(const Shell *s, int ms) {
  for (int k = 0; k < 9; k++) {
    const int t = ms - k * 16;
    if (t < 0) break;
    const int left = 256 - t * 256 / RISE_MS;
    const int climb = 256 - ((left * left) >> 8);  // decelerates to the apex
    const int x16 = s->from_x * 16 + (s->x - s->from_x) * climb / 16;
    const int y16 = s->from_y * 16 + (s->y - s->from_y) * climb / 16;
    canvas_splat(x16, y16, k == 0 ? s_hot : s_gold, (k == 0 ? 420 : 300 - k * 30) * (left + 90) / 346);
  }
}

static void prv_draw_burst(const Shell *s, int index, int ms) {
  // Flash that lights the smoke around the burst.
  if (ms < 420) {
    const int f = 256 - ms * 256 / 420;
    canvas_glow(s->x, s->y, s->radius * 3 / 4, prv_lerp(prv_adapt(s->core), WHITE, f / 5), (f * f) >> 9);
  }

  const Rgb core = prv_adapt(s->core), tip = prv_adapt(s->tip);
  const int u = ms * 1024 / s->life;
  for (int k = 0; k < s->trail; k++) {
    const int v = u - k * 20;
    if (v < 0) break;
    const int reach = prv_ease(v) * s->radius;                    // px * 1024
    const int drop16 = (((v * v) >> 10) * s->gravity) >> 6;       // px * 16
    // White-hot, then core, then tip.
    const Rgb color = v < 160 ? prv_lerp(s_hot, core, v * 256 / 160)
                              : prv_lerp(core, tip, (v - 160) * 256 / 864);
    // Bright for the first half, then a smooth fade. The tail is dimmer.
    int level = u < 560 ? 700 : 700 * (1024 - u) / 464;
    level = level * (s->trail - k) / s->trail;
    for (int i = 0; i < SPARKS; i++) {
      int l = level;
      if (u > 640) {  // embers twinkle as they die
        const int phase = (ms / 45 + i * 7 + index * 3) & 7;
        l = phase < 3 ? l / 4 : l;
      }
      const int x16 = s->x * 16 + ((s->dir[i][0] * reach) >> 14);
      const int y16 = s->y * 16 + ((s->dir[i][1] * reach) >> 14) + drop16;
      canvas_splat(x16, y16, color, l);
      if (k == 0) {  // the head is a round, 2 to 3 pixel wide ember
        canvas_splat(x16 + 14, y16, color, l);
        canvas_splat(x16, y16 + 14, color, l);
        canvas_splat(x16 + 14, y16 + 14, color, l);
      }
    }
  }
}

void fireworks_draw(int ms) {
  for (int i = 0; i < SHELLS; i++) {
    const Shell *s = &s_shells[i];
    const int t = ms - s->launch;
    if (t < 0) continue;
    if (t < RISE_MS) {
      prv_draw_rise(s, t);
    } else if (t - RISE_MS < s->life) {
      prv_draw_burst(s, i, t - RISE_MS);
    }
  }
}

bool fireworks_light(int ms, Rgb *out) {
  int r = 0, g = 0, b = 0, total = 0;
  for (int i = 0; i < SHELLS; i++) {
    const Shell *s = &s_shells[i];
    const int t = ms - s->launch - RISE_MS;
    if (t < 0 || t >= s->life) continue;
    const int u = t * 1024 / s->life;
    const int left = 256 - u / 4;
    int power = (left * left) >> 8;
    power = (power * power) >> 8;  // the newest burst dominates
    const Rgb c = prv_lerp(s->core, s->tip, u / 4);
    r += c.r * power;
    g += c.g * power;
    b += c.b * power;
    total += power;
  }
  if (total < 6) return false;
  // Overlapping bursts average out to a pale mix, so remove most of the grey.
  int low = r < g ? r : g;
  if (b < low) low = b;
  low = low * 7 / 10;
  r -= low;
  g -= low;
  b -= low;
  int peak = r > g ? r : g;
  if (b > peak) peak = b;
  // Full brightness, plus a little white so that every screen colour and the
  // time stay readable under a strongly tinted light.
  const int scale = peak / 225 + 1;
  *out = (Rgb) { 30 + r / scale, 30 + g / scale, 30 + b / scale };
  return true;
}
