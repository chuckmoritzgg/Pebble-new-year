#!/usr/bin/env python3
"""Rasterise Bodoni Moda into antialiased 2-bit glyph sheets (needs Pillow).

Pebble's own font format is 1-bit, which breaks Bodoni's hairlines, so the
watchface draws these sheets itself. Run from the repository root.

Sheet: u16 count, then count * {u16 offset, u8 w, u8 h, i8 dx, i8 dy, u8 advance,
u8 pad}, then rows of 2-bit coverage, 4 pixels per byte, low bits first.
dy is measured from the top of a capital letter.
"""
import struct
from PIL import Image, ImageDraw, ImageFont

FONT = 'resources/fonts/BodoniModa-Medium.ttf'


def sheet(path, strings, cap_height):
    size = 1
    while True:  # largest size whose "H" is not taller than cap_height
        box = ImageFont.truetype(FONT, size + 1).getbbox('H', anchor='ls')
        if -box[1] > cap_height:
            break
        size += 1
    font = ImageFont.truetype(FONT, size)
    entries, data = [], bytearray()
    for s in strings:
        x0, y0, x1, y1 = font.getbbox(s, anchor='ls')
        w, h = x1 - x0, y1 - y0
        im = Image.new('L', (w, h), 0)
        ImageDraw.Draw(im).text((-x0, -y0), s, font=font, fill=255, anchor='ls')
        entries.append((len(data), w, h, x0, y0 + cap_height, round(font.getlength(s))))
        px = im.load()
        for y in range(h):
            row = bytearray((w + 3) // 4)
            for x in range(w):
                # Slight lift keeps hairlines visible on the reflective display.
                a = min(3, int((px[x, y] / 255) ** 0.8 * 3 + 0.5))
                row[x // 4] |= a << (2 * (x % 4))
            data += row
    base = 2 + 8 * len(entries)
    with open(path, 'wb') as f:
        f.write(struct.pack('<H', len(entries)))
        for off, w, h, dx, dy, adv in entries:
            f.write(struct.pack('<HBBbbBx', base + off, w, h, dx, dy, adv))
        f.write(data)
    print(path, 'font size', size, base + len(data), 'bytes')


sheet('resources/data/numerals.bin', [str(n) for n in range(1, 13)], 23)
sheet('resources/data/digits_large.bin', '0123456789', 82)
sheet('resources/data/digits_small.bin', '0123456789', 52)
sheet('resources/data/caps.bin', '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ', 12)
