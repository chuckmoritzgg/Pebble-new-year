#include "canvas.h"
#include "face.h"
#include "fireworks.h"

#define SHOW_INTERVAL_S 20
#define FRAME_MS 33
#define MAX_STEP_MS 120
#define LOW_BATTERY_PERCENT 10

static Window *s_window;
static Layer *s_layer;
static AppTimer *s_timer;  // next frame during a show, next show otherwise
static bool s_showing, s_light_on, s_light_allowed;
static int s_elapsed;      // ms into the current show
static uint16_t s_last_ms;
#ifdef LOG_LIGHT  // define at the top of this file to trace shows
static int s_frames;
#endif

static void prv_schedule_show(void);

// Advances the show clock. The seconds and milliseconds of time_ms() do not
// always roll over together, so only the millisecond part is used. That also
// keeps a show steady when the phone corrects the time.
static void prv_advance_clock(void) {
  const uint16_t ms = time_ms(NULL, NULL);
  const int step = (ms + 1000 - s_last_ms) % 1000;
  s_last_ms = ms;
  s_elapsed += step < MAX_STEP_MS ? step : MAX_STEP_MS;
}

static void prv_light_off(void) {
  if (!s_light_on) return;
  s_light_on = false;
  light_enable(false);
  light_set_system_color();
}

static void prv_update_light(int ms) {
  Rgb c;
  if (!s_light_allowed || !fireworks_light(ms, &c)) {
    prv_light_off();
    return;
  }
  // No-op on Pebble Round 2, whose backlight is white only.
  light_set_color_rgb888(((uint32_t)c.r << 16) | (c.g << 8) | c.b);
#ifdef LOG_LIGHT
  APP_LOG(APP_LOG_LEVEL_INFO, "light %d ms #%02x%02x%02x", ms, c.r, c.g, c.b);
#endif
  if (!s_light_on) {
    s_light_on = true;
    light_enable(true);
  }
}

static void prv_stop_show(void) {
#ifdef LOG_LIGHT
  if (s_showing) APP_LOG(APP_LOG_LEVEL_INFO, "show over: %d frames in %d ms", s_frames, s_elapsed);
  s_frames = 0;
#endif
  s_showing = false;
  prv_light_off();
  layer_mark_dirty(s_layer);
}

static void prv_frame(void *context) {
  s_timer = NULL;
  prv_advance_clock();
  if (fireworks_finished(s_elapsed)) {
    prv_stop_show();
    prv_schedule_show();
    return;
  }
  prv_update_light(s_elapsed);
  layer_mark_dirty(s_layer);
  s_timer = app_timer_register(FRAME_MS, prv_frame, NULL);
}

static void prv_start_show(void *context) {
  s_timer = NULL;
  const BatteryChargeState battery = battery_state_service_peek();
  s_light_allowed = !quiet_time_is_active() &&
                    (battery.is_plugged || battery.charge_percent > LOW_BATTERY_PERCENT);
  fireworks_start(layer_get_bounds(s_layer).size);
  s_elapsed = 0;
  s_last_ms = time_ms(NULL, NULL);
  s_showing = true;
  prv_frame(NULL);
}

// Shows start at :00, :20 and :40. One timer, so the watch sleeps in between.
static void prv_schedule_show(void) {
  time_t s;
  uint16_t ms;
  time_ms(&s, &ms);
  const int wait = (SHOW_INTERVAL_S - s % SHOW_INTERVAL_S) * 1000 - ms;
  s_timer = app_timer_register(wait > 0 ? wait : 1, prv_start_show, NULL);
}

static void prv_cancel_timer(void) {
  if (s_timer) app_timer_cancel(s_timer);
  s_timer = NULL;
}

// Notifications and menus cover the face: stop the show and release the light.
static void prv_focus(bool in_focus) {
  prv_cancel_timer();
  prv_stop_show();
  if (in_focus) prv_schedule_show();
}

static void prv_draw(Layer *layer, GContext *ctx) {
  const time_t t = time(NULL);
  const struct tm *now = localtime(&t);
  if (canvas_begin(ctx)) {
    if (s_showing) fireworks_draw(s_elapsed);
#ifdef LOG_LIGHT
    s_frames += s_showing;
#endif
    face_draw_glyphs(now, layer_get_unobstructed_bounds(layer));
    canvas_end(ctx);
  }
  face_draw_hands(ctx, now, layer_get_bounds(layer));
}

static void prv_tick(struct tm *now, TimeUnits changed) {
  layer_mark_dirty(s_layer);
}

static void prv_unobstructed_changed(void *context) {
  layer_mark_dirty(s_layer);
}

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_layer, prv_draw);
  layer_add_child(root, s_layer);
  face_load();
}

static void prv_window_unload(Window *window) {
  face_unload();
  layer_destroy(s_layer);
}

static void prv_init(void) {
  fireworks_init();
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, true);

  tick_timer_service_subscribe(MINUTE_UNIT, prv_tick);
  app_focus_service_subscribe(prv_focus);
  unobstructed_area_service_subscribe((UnobstructedAreaHandlers) {
    .did_change = prv_unobstructed_changed,
  }, NULL);
  prv_schedule_show();
}

static void prv_deinit(void) {
  prv_cancel_timer();
  prv_light_off();
  unobstructed_area_service_unsubscribe();
  app_focus_service_unsubscribe();
  tick_timer_service_unsubscribe();
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
