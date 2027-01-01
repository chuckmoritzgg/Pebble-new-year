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
  ICON_STORM,
  ICON_COUNT,
  ICON_NONE = -1
} IconId;

typedef struct {
  bool visible;
  int8_t icon;      // IconId; the label is used when there is none
  uint8_t percent;  // fill of the battery icon
  char label[4];
  char value[12];
  char suffix[4];   // shown after the value only where there is plenty of room
} Complication;

void complications_init(void);
// Reads the sensors. Call when something may have changed, not per frame.
void complications_refresh(void);
const Complication *complication_in_slot(int slot);

// Stores a weather report if the message has one. Returns true if it did.
bool complications_receive(DictionaryIterator *message);
// True when weather is shown and the last report is getting old.
bool complications_want_weather(void);
