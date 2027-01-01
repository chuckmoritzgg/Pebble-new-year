#include "complications.h"

#define PERSIST_KEY_WEATHER 2
#define WEATHER_REFRESH_S (55 * 60)
#define WEATHER_EXPIRY_S (3 * 60 * 60)

typedef struct {
  int32_t time;
  int16_t tenths;  // of a degree Celsius
  int8_t icon;
} Weather;

static Weather s_weather;
static Complication s_slots[SLOT_COUNT];

static const char *const s_days[] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
static const char *const s_months[] = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                        "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };

void complications_init(void) {
  s_weather = (Weather) { .icon = ICON_CLOUD };
  if (persist_get_size(PERSIST_KEY_WEATHER) == (int)sizeof(s_weather)) {
    persist_read_data(PERSIST_KEY_WEATHER, &s_weather, sizeof(s_weather));
  }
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

static int prv_age(void) {
  return s_weather.time ? (int)(time(NULL) - s_weather.time) : WEATHER_EXPIRY_S;
}

static void prv_fill_weather(Complication *c) {
  const int age = prv_age();
  c->icon = s_weather.icon;
  if (age < -60 || age >= WEATHER_EXPIRY_S) {
    strcpy(c->value, "--");
    c->icon = ICON_CLOUD;
    return;
  }
  int tenths = s_weather.tenths;
  if (g_settings.fahrenheit) tenths = tenths * 9 / 5 + 320;
  const int degrees = (tenths + (tenths < 0 ? -5 : 5)) / 10;
  snprintf(c->value, sizeof(c->value), "%d\xb0", degrees);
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
  const struct tm *now = localtime(&t);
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
        prv_fill_weather(c);
        break;
      case COMP_WEEK:
        strcpy(c->label, "WK");
        snprintf(c->value, sizeof(c->value), "%d", prv_iso_week(now));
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
  const Tuple *temp = dict_find(message, MESSAGE_KEY_WeatherTemp);
  const Tuple *icon = dict_find(message, MESSAGE_KEY_WeatherIcon);
  if (!temp || !icon) return false;
  const int id = (int)icon->value->int32;
  s_weather = (Weather) {
    .time = (int32_t)time(NULL),
    .tenths = (int16_t)temp->value->int32,
    .icon = id >= ICON_SUN && id < ICON_COUNT ? id : ICON_CLOUD,
  };
  persist_write_data(PERSIST_KEY_WEATHER, &s_weather, sizeof(s_weather));
  return true;
}

bool complications_want_weather(void) {
  const int age = prv_age();
  return settings_uses(COMP_WEATHER) && (age < -60 || age >= WEATHER_REFRESH_S);
}
