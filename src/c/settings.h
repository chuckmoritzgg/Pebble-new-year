#pragma once
#include <pebble.h>

typedef enum { DIAL_ANALOG, DIAL_DIGITAL } Dial;
typedef enum { THEME_DARK, THEME_LIGHT } Theme;

typedef enum {
  COMP_NONE,
  COMP_DATE,
  COMP_BATTERY,
  COMP_STEPS,
  COMP_HEART_RATE,
  COMP_WEATHER,
  COMP_WEEK,
  COMP_PICK_1,  // the user's complications from the Pebble app
  COMP_PICK_5 = COMP_PICK_1 + 4,
  COMP_COUNT
} CompType;

#define SLOT_COUNT 4

// Values match the option values in src/pkjs/config.js.
typedef struct {
  uint8_t dial;
  uint8_t theme;
  uint16_t interval_s;  // seconds between shows, 0 = never
  bool backlight;
  uint8_t unused;  // keeps the layout stored by version 1.1
  // Round: top, right, bottom, left.
  // Rectangular: top left, top right, bottom left, bottom right.
  uint8_t slots[SLOT_COUNT];
} Settings;

extern Settings g_settings;

void settings_load(void);
// Applies any settings in the message. Returns true if there were some.
bool settings_receive(DictionaryIterator *message);
