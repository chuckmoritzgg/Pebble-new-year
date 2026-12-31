# Feuerwerk

A watchface with fireworks for Pebble Time 2 (`emery`) and Pebble Round 2 (`gabbro`).

| Pebble Time 2 | Pebble Round 2 |
| --- | --- |
| ![Time 2](docs/time2.gif) | ![Round 2](docs/round2.gif) |

- **Every 20 seconds** (:00, :20, :40) five shells burst behind the time, for about 5.5 seconds. Each show is random.
- **Backlight:** on Time 2 it follows the colour of the newest burst. Round 2 has a white-only backlight, so there it lights up white during the show.
- **Round 2:** Arabic numerals around the dial and bevelled dauphine hands. The date moves out of the way of the hands.
- **Time 2:** large stacked hours and minutes in 12 or 24-hour format. They move to one line when Timeline Quick View is open.
- **Battery:** the backlight stays off during Quiet Time, and at 10 % battery or less unless the watch is charging.

## Build and install

```sh
uv tool install pebble-tool --python 3.13
pebble sdk install latest
pebble build
pebble install --emulator emery     # or gabbro
pebble install --phone <phone-ip>   # a real watch
```

## Code

- `src/c/main.c`: timing, backlight, window
- `src/c/fireworks.c`: composes and draws a show
- `src/c/face.c`: the two dials
- `src/c/canvas.c`: dithered additive drawing and antialiased glyphs
- `tools/make_glyphs.py`: regenerates `resources/data` from the font (needs Pillow)

Typeface: Bodoni Moda, SIL Open Font License (`resources/fonts/OFL.txt`).
