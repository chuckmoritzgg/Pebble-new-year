#pragma once
#include "canvas.h"

void fireworks_init(void);
// Composes a new random show. All later calls take ms since this moment.
void fireworks_start(GSize size);
bool fireworks_finished(int ms);
void fireworks_draw(int ms);
// Colour the show currently casts on its surroundings. Returns false when it
// casts too little light to be worth keeping the backlight on.
bool fireworks_light(int ms, Rgb *out);
