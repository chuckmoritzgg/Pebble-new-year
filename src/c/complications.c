#include "complications.h"

#define PERSIST_KEY_OLD_WEATHER 2
#define PERSIST_KEY_READINGS 3
#define REFRESH_S (55 * 60)
#define EXPIRY_S (3 * 60 * 60)

typedef struct {
  int32_t received;  // 0 = never
  int32_t moment;    // shown as a time of day instead of the text if not 0
  int8_t icon;
  char text[23];     // UTF-8
} Reading;

// Persisted as one value, which may take up 256 bytes.
_Static_assert(sizeof(Reading) * READING_COUNT <= PERSIST_DATA_MAX_LENGTH, "readings too large");

static Reading s_readings[READING_COUNT];
static bool s_connected;
static Complication s_slots[SLOT_COUNT];

static const char *const s_days[] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
static const char *const s_months[] = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                        "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };

void complications_init(void) {
  s_connected = connection_service_peek_pebble_app_connection();
  persist_delete(PERSIST_KEY_OLD_WEATHER);
  if (persist_get_size(PERSIST_KEY_READINGS) == (int)sizeof(s_readings)) {
    persist_read_data(PERSIST_KEY_READINGS, s_readings, sizeof(s_readings));
  }
}

void complications_set_connected(bool connected) {
  s_connected = connected;
}

static bool prv_leap(int year) {
  return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

// ISO 8601: weeks start on Monday, week 1 holds the first Thursday.
static int prv_iso_week(const struct tm *t) {
  const int weekday = (t->tm_wday + 6) % 7;  // Monday = 0
  int year = t->tm_year + 1900;
  // Day of the year of this week's Thursday, which decides the year.
  int thursday = t->tm_yday - weekday + 3;
  if (thursday < 0) {
    year--;
    thursday += prv_leap(year) ? 366 : 365;
  } else if (thursday >= (prv_leap(year) ? 366 : 365)) {
    thursday -= prv_leap(year) ? 366 : 365;
  }
  return thursday / 7 + 1;
}

static bool prv_older_than(const Reading *r, int seconds) {
  const int age = (int)(time(NULL) - r->received);
  return !r->received || age < -60 || age >= seconds;
}

static void prv_fill_reading(Complication *c, int id) {
  const Reading *r = &s_readings[id];
  c->icon = r->received ? r->icon : id == 0 ? ICON_CLOUD : ICON_STAR;
  // The weather stays useful for a while without the phone, the rest may not.
  const bool reachable = id == 0 || s_connected;
  if (prv_older_than(r, EXPIRY_S) || !reachable) {
    strcpy(c->value, "--");
  } else if (r->moment) {
    const time_t moment = r->moment;
    strftime(c->value, sizeof(c->value), clock_is_24h_style() ? "%H:%M" : "%I:%M",
             localtime(&moment));
  } else if (r->text[0]) {
    strncpy(c->value, r->text, sizeof(c->value) - 1);
  } else {
    c->visible = false;  // the user picked fewer complications than this
  }
}

static void prv_fill_steps(Complication *c) {
  const int steps = (int)health_service_sum_today(HealthMetricStepCount);
  c->icon = ICON_STEPS;
  if (steps < 10000) {
    snprintf(c->value, sizeof(c->value), "%d", steps);
  } else {
    snprintf(c->value, sizeof(c->value), "%d.%dK", steps / 1000, steps / 100 % 10);
  }
}

static void prv_fill_heart_rate(Complication *c) {
  const int bpm = (int)health_service_peek_current_value(HealthMetricHeartRateBPM);
  c->icon = ICON_HEART;
  if (bpm > 0) {
    snprintf(c->value, sizeof(c->value), "%d", bpm);
  } else {
    strcpy(c->value, "--");
  }
}

void complications_refresh(void) {
  const time_t t = time(NULL);
  const struct tm today = *localtime(&t);  // a copy: localtime() reuses its result
  const struct tm *now = &today;
  for (int i = 0; i < SLOT_COUNT; i++) {
    Complication *c = &s_slots[i];
    *c = (Complication) { .visible = true, .icon = ICON_NONE };
    switch (g_settings.slots[i]) {
      case COMP_DATE:
        strcpy(c->label, s_days[now->tm_wday]);
        snprintf(c->value, sizeof(c->value), "%d", now->tm_mday);
        strcpy(c->suffix, s_months[now->tm_mon]);
        break;
      case COMP_BATTERY:
        c->icon = ICON_BATTERY;
        c->percent = battery_state_service_peek().charge_percent;
        snprintf(c->value, sizeof(c->value), "%d%%", c->percent);
        break;
      case COMP_STEPS:
        prv_fill_steps(c);
        break;
      case COMP_HEART_RATE:
        prv_fill_heart_rate(c);
        break;
      case COMP_WEATHER:
        prv_fill_reading(c, 0);
        break;
      case COMP_WEEK:
        strcpy(c->label, "WK");
        snprintf(c->value, sizeof(c->value), "%d", prv_iso_week(now));
        break;
      case COMP_PICK_1 ... COMP_PICK_5:
        prv_fill_reading(c, g_settings.slots[i] - COMP_PICK_1 + 1);
        break;
      default:
        c->visible = false;
        break;
    }
  }
}

const Complication *complication_in_slot(int slot) {
  return &s_slots[slot];
}

bool complications_receive(DictionaryIterator *message) {
  const Tuple *id = dict_find(message, MESSAGE_KEY_ReadingId);
  const Tuple *icon = dict_find(message, MESSAGE_KEY_ReadingIcon);
  const Tuple *text = dict_find(message, MESSAGE_KEY_ReadingText);
  const Tuple *moment = dict_find(message, MESSAGE_KEY_ReadingTime);
  if (!id || !icon || !text || text->type != TUPLE_CSTRING || !moment) return false;
  const int index = (int)id->value->int32, icon_id = (int)icon->value->int32;
  if (index < 0 || index >= READING_COUNT) return false;
  Reading *r = &s_readings[index];
  *r = (Reading) {
    .received = (int32_t)time(NULL),
    .moment = moment->value->int32,
    .icon = icon_id >= 0 && icon_id < ICON_COUNT ? icon_id : ICON_STAR,
  };
  strncpy(r->text, text->value->cstring, sizeof(r->text) - 1);
  persist_write_data(PERSIST_KEY_READINGS, s_readings, sizeof(s_readings));
  return true;
}

int complications_wanted_readings(void) {
  int mask = 0;
  for (int i = 0; i < SLOT_COUNT; i++) {
    const int type = g_settings.slots[i];
    if (type == COMP_WEATHER) mask |= 1;
    if (type >= COMP_PICK_1 && type <= COMP_PICK_5) mask |= 1 << (type - COMP_PICK_1 + 1);
  }
  return mask;
}

bool complications_want_update(void) {
  const int mask = complications_wanted_readings();
  for (int i = 0; i < READING_COUNT; i++) {
    if ((mask & (1 << i)) && prv_older_than(&s_readings[i], REFRESH_S)) return true;
  }
  return false;
}
