#pragma once
#include "settings.h"

// Same order as resources/data/icons.bin.
typedef enum {
  ICON_BATTERY,
  ICON_STEPS,
  ICON_HEART,
  ICON_SUN,
  ICON_MOON,
  ICON_CLOUD,
  ICON_RAIN,
  ICON_SNOW,
  ICON_CALENDAR,
  ICON_PHONE,
  ICON_MUSIC,
  ICON_BELL,
  ICON_CHART,
  ICON_HOME,
  ICON_LIST,
  ICON_STAR,
  ICON_COUNT,
  ICON_NONE = -1
} IconId;

typedef struct {
  bool visible;
  int8_t icon;      // IconId; the label is used when there is none
  uint8_t percent;  // fill of the battery icon
  char label[4];
  char value[24];   // UTF-8
  char suffix[4];   // shown after the value only where there is plenty of room
} Complication;

void complications_init(void);
// Call from the connection event. The firmware reports a lost phone only after
// about 20 seconds, so short dropouts do not show.
void complications_set_connected(bool connected);
// Reads the sensors. Call when something may have changed, not per frame.
void complications_refresh(void);
const Complication *complication_in_slot(int slot);

// Readings come from the phone: 0 is the weather, 1 to 5 are the complications
// the user picked in the Pebble app.
#define READING_COUNT 6

// Stores a reading if the message has one. Returns true if it did.
bool complications_receive(DictionaryIterator *message);
// Bit mask of the readings that are shown.
int complications_wanted_readings(void);
// True when a shown reading is missing or getting old.
bool complications_want_update(void);
