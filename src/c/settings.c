#include "settings.h"

#define PERSIST_KEY_SETTINGS 1

Settings g_settings;

void settings_load(void) {
  g_settings = (Settings) {
    .dial = PBL_IF_ROUND_ELSE(DIAL_ANALOG, DIAL_DIGITAL),
    .theme = THEME_DARK,
    .interval_s = 20,
    .backlight = true,
#if defined(PBL_ROUND)
    .slots = { COMP_NONE, COMP_STEPS, COMP_DATE, COMP_BATTERY },
#else
    .slots = { COMP_BATTERY, COMP_STEPS, COMP_DATE, COMP_NONE },
#endif
  };
  if (persist_get_size(PERSIST_KEY_SETTINGS) == (int)sizeof(g_settings)) {
    persist_read_data(PERSIST_KEY_SETTINGS, &g_settings, sizeof(g_settings));
  }
}

// Clay sends select values as strings and toggles as integers.
static bool prv_read(DictionaryIterator *message, uint32_t key, int max, int *out) {
  const Tuple *t = dict_find(message, key);
  if (!t) return false;
  const int value = t->type == TUPLE_CSTRING ? atoi(t->value->cstring) : (int)t->value->int32;
  if (value < 0 || value > max) return false;
  *out = value;
  return true;
}

bool settings_receive(DictionaryIterator *message) {
  Settings s = g_settings;
  bool any = false;
  int v;
  if (prv_read(message, MESSAGE_KEY_Dial, DIAL_DIGITAL, &v)) { s.dial = v; any = true; }
  if (prv_read(message, MESSAGE_KEY_Theme, THEME_LIGHT, &v)) { s.theme = v; any = true; }
  if (prv_read(message, MESSAGE_KEY_Interval, 3600, &v)) { s.interval_s = v; any = true; }
  if (prv_read(message, MESSAGE_KEY_Backlight, 1, &v)) { s.backlight = v; any = true; }
  if (prv_read(message, MESSAGE_KEY_Fahrenheit, 1, &v)) { s.fahrenheit = v; any = true; }
  const uint32_t slot_keys[SLOT_COUNT] = { MESSAGE_KEY_Slot0, MESSAGE_KEY_Slot1,
                                           MESSAGE_KEY_Slot2, MESSAGE_KEY_Slot3 };
  for (int i = 0; i < SLOT_COUNT; i++) {
    if (prv_read(message, slot_keys[i], COMP_COUNT - 1, &v)) { s.slots[i] = v; any = true; }
  }
  if (any) {
    g_settings = s;
    persist_write_data(PERSIST_KEY_SETTINGS, &g_settings, sizeof(g_settings));
  }
  return any;
}

bool settings_uses(CompType type) {
  for (int i = 0; i < SLOT_COUNT; i++) {
    if (g_settings.slots[i] == type) return true;
  }
  return false;
}
