# Feuerwerk

A watchface with fireworks for Pebble Time 2 (`emery`) and Pebble Round 2 (`gabbro`).

| Pebble Time 2 | Pebble Round 2 |
| --- | --- |
| ![Time 2](docs/time2.gif) | ![Round 2](docs/round2.gif) |

The previews show the default look of each watch. All of this can be changed in the Pebble app under the watchface's settings:

- **Time:** hands with a numbered dial, or large digits. Both work on both watches.
- **Theme:** dark or light. In light mode the sparks are drawn like ink on white.
- **Fireworks:** every 20 seconds, 1, 5, 15, 30 or 60 minutes, or off. Each show is random and lasts about 5 seconds. Saving the settings plays one as a preview.
- **Backlight during fireworks:** on or off. On Time 2 it follows the colour of the newest burst. Round 2 has a white-only backlight. It stays off during Quiet Time, and at 10 % battery or less unless the watch is charging.
- **Four complications:** date, battery, steps, weather, ISO week number, heart rate (Time 2 only), and the user's own Pebble complications 1 to 5.

Weather and the Pebble complications come from the Pebble app through its [plugin API](https://developer.repebble.com/guides/plugins/preview/), which needs version 2.0 or later of the app. Weather is for the user's first weather location, in their units. Pebble complications are the readings picked in the app under Settings, Plugins, Complications: the next event, the phone battery or anything an installed plugin offers. The watchface itself has no internet access.

## Build and install

```sh
uv tool install pebble-tool --python 3.13
pebble sdk install latest
pebble build
pebble install --emulator emery     # or gabbro
pebble install --phone <phone-ip>   # a real watch
```

## Code

- `src/c/main.c`: timing, backlight, messages, window
- `src/c/settings.c`: stored settings and their defaults
- `src/c/complications.c`: values from the watch's sensors and the phone
- `src/c/fireworks.c`: composes and draws a show
- `src/c/face.c`: the two dials, themes and complication layout
- `src/c/canvas.c`: dithered drawing and antialiased glyphs
- `src/pkjs/`: settings page (Clay) and plugin readings, run on the phone
- `tools/make_glyphs.py`: regenerates `resources/data` from the font, plus the icons (needs Pillow)

Typeface: Bodoni Moda, SIL Open Font License (`resources/fonts/OFL.txt`).
