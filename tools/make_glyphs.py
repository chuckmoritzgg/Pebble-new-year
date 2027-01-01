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


def write(path, glyphs):
    """glyphs: (dx, dy, advance, 'L' image) tuples."""
    entries, data = [], bytearray()
    for dx, dy, advance, im in glyphs:
        w, h = im.size
        entries.append((len(data), w, h, dx, dy, advance))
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
        for off, w, h, dx, dy, advance in entries:
            f.write(struct.pack('<HBBbbBx', base + off, w, h, dx, dy, advance))
        f.write(data)
    print(path, base + len(data), 'bytes')


def sheet(path, strings, cap_height):
    size = 1
    while True:  # largest size whose "H" is not taller than cap_height
        box = ImageFont.truetype(FONT, size + 1).getbbox('H', anchor='ls')
        if -box[1] > cap_height:
            break
        size += 1
    font = ImageFont.truetype(FONT, size)
    glyphs = []
    for s in strings:
        x0, y0, x1, y1 = font.getbbox(s, anchor='ls')
        im = Image.new('L', (x1 - x0, y1 - y0), 0)
        ImageDraw.Draw(im).text((-x0, -y0), s, font=font, fill=255, anchor='ls')
        glyphs.append((x0, y0 + cap_height, round(font.getlength(s)), im))
    write(path, glyphs)


def icon(width, draw):
    """Draws at 16x on a 12 px tall canvas and scales down."""
    z = 16
    im = Image.new('L', (width * z, 12 * z), 0)
    d = ImageDraw.Draw(im)
    pts = lambda *p: [(x * z, y * z) for x, y in p]
    draw(d, pts)
    return 0, 0, width, im.resize((width, 12), Image.BOX)


def battery(d, p):  # the watchface fills x 2..11, y 4..7
    d.rectangle(p((0, 2), (14, 9.99)), fill=255)
    d.rectangle(p((1, 3), (12.99, 8.99)), fill=0)
    d.rectangle(p((15, 4), (15.99, 7.99)), fill=255)


def steps(d, p):  # two footprints
    for x, y in ((0.5, 3.5), (6.5, 0)):
        d.ellipse(p((x, y), (x + 4.5, y + 5.4)), fill=255)
        d.ellipse(p((x + 0.7, y + 5.9), (x + 3.8, y + 8.4)), fill=255)


def heart(d, p):
    d.ellipse(p((0, 1), (6.6, 7.4)), fill=255)
    d.ellipse(p((5.4, 1), (12, 7.4)), fill=255)
    d.polygon(p((0.6, 5.8), (11.4, 5.8), (6, 11.6)), fill=255)


def sun(d, p):
    d.ellipse(p((3.5, 3), (9.5, 9)), fill=255)
    for a, b in (((6, 0), (7, 1.8)), ((6, 10.2), (7, 12)), ((0.5, 5.5), (2.3, 6.5)), ((10.7, 5.5), (12.5, 6.5))):
        d.rectangle(p(a, b), fill=255)
    for x, y in ((2.2, 1.7), (9.3, 1.7), (2.2, 8.8), (9.3, 8.8)):
        d.ellipse(p((x, y), (x + 1.5, y + 1.5)), fill=255)


def moon(d, p):
    d.ellipse(p((1, 0.5), (12, 11.5)), fill=255)
    d.ellipse(p((4.6, -0.8), (14, 8.6)), fill=0)


def cloud(d, p, dy=0):
    d.ellipse(p((0, 4 + dy), (5.4, 9 + dy)), fill=255)
    d.ellipse(p((3, 1 + dy), (10, 8 + dy)), fill=255)
    d.ellipse(p((8, 3.6 + dy), (14, 9 + dy)), fill=255)
    d.rectangle(p((2.7, 6 + dy), (11, 9 + dy)), fill=255)


def rain(d, p):
    cloud(d, p, -1)
    for x in (3, 7, 11):
        d.line(p((x, 9), (x - 1.2, 11.8)), fill=255, width=18)


def snow(d, p):
    cloud(d, p, -1)
    for x, y in ((2.5, 9.6), (6.2, 10.2), (9.9, 9.6)):
        d.ellipse(p((x, y), (x + 1.8, y + 1.8)), fill=255)


def calendar(d, p):
    d.rectangle(p((0, 1.5), (12, 12)), fill=255)
    d.rectangle(p((1, 5), (10.99, 10.99)), fill=0)
    for x in (2.5, 8):
        d.rectangle(p((x, 0), (x + 1.5, 3)), fill=255)
    for x, y in ((6, 6), (3, 8.5), (6, 8.5)):
        d.rectangle(p((x + 0.5, y), (x + 2.2, y + 1.5)), fill=255)


def phone(d, p):
    d.rounded_rectangle(p((0.5, 0), (7.5, 12)), radius=20, fill=255)
    d.rectangle(p((1.5, 2), (6.49, 8.99)), fill=0)
    d.rectangle(p((3.2, 10), (4.8, 10.9)), fill=0)


def music(d, p):
    d.ellipse(p((0, 8), (4.4, 12)), fill=255)
    d.ellipse(p((6.4, 7), (10.8, 11)), fill=255)
    d.rectangle(p((3.2, 1.5), (4.4, 10)), fill=255)
    d.rectangle(p((9.6, 0.5), (10.8, 9)), fill=255)
    d.polygon(p((3.2, 1.5), (10.8, 0), (10.8, 2.8), (3.2, 4.3)), fill=255)


def bell(d, p):
    d.pieslice(p((1.5, 0.5), (9.5, 9.5)), 180, 360, fill=255)
    d.polygon(p((1.5, 5), (9.5, 5), (11, 9.5), (0, 9.5)), fill=255)
    d.ellipse(p((4, 9), (7, 12)), fill=255)


def chart(d, p):
    for x, y in ((0, 8), (3.2, 5), (6.4, 6.5), (9.6, 1)):
        d.rectangle(p((x, y), (x + 2.2, 12)), fill=255)


def home(d, p):
    d.polygon(p((6, 0.3), (12.3, 6.5), (-0.3, 6.5)), fill=255)
    d.rectangle(p((1.7, 6), (10.3, 12)), fill=255)
    d.rectangle(p((4.8, 8), (7.2, 12)), fill=0)


def checklist(d, p):
    for y in (1, 5.2, 9.4):
        d.rectangle(p((0, y), (2, y + 1.8)), fill=255)
        d.rectangle(p((3.8, y + 0.2), (12, y + 1.4)), fill=255)


def star(d, p):  # four-pointed spark
    d.polygon(p((6, 0), (7.5, 4.5), (12, 6), (7.5, 7.5), (6, 12), (4.5, 7.5), (0, 6), (4.5, 4.5)), fill=255)


sheet('resources/data/numerals_23.bin', [str(n) for n in range(1, 13)], 23)
sheet('resources/data/numerals_18.bin', [str(n) for n in range(1, 13)], 18)
sheet('resources/data/digits_large.bin', '0123456789', 82)
sheet('resources/data/digits_small.bin', '0123456789', 52)
sheet('resources/data/caps.bin', '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ%.\u00b0-:/,+$\u20ac\u00a3&\'()', 12)
# Same order as IconId in src/c/complications.h.
write('resources/data/icons.bin', [
    icon(16, battery), icon(11, steps), icon(12, heart), icon(13, sun), icon(13, moon),
    icon(14, cloud), icon(14, rain), icon(14, snow),
    icon(12, calendar), icon(8, phone), icon(11, music), icon(11, bell), icon(12, chart),
    icon(12, home), icon(12, checklist), icon(12, star)])
