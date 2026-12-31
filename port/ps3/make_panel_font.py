#!/usr/bin/env python3
"""Builds ps3panel_font.h: the letters and the shapes of the panel (ps3panel.c), as a texture of coverage, four bits a
texel. The letters are DejaVu Sans Condensed's and, for the title and the tabs, Anton's (port/third_party/fonts, with
their licences)."""
import math
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
W, H, SIZE, LINE = 512, 256, 20, 25  # ps3panel.h PANEL_W, PANEL_H
MORE = "áéíóúñÁÉÍÓÚÑ✕○△¿¡"
BIG = [("TITLE", 40, "AjustesSettings"), ("TAB", 23, "VídeoEfectosImagenSonidoJuegoControlesVideoEffectsDisplaySoundGameControls")]  # only the letters that ps3panel.c writes
font = ImageFont.truetype(os.path.join(HERE, "..", "third_party", "fonts", "dejavu", "DejaVuSansCondensed.ttf"), SIZE)
img = Image.new("L", (W, H))
d = ImageDraw.Draw(img)
glyphs, x, y = [], 0, 0
for c in [chr(i) for i in range(32, 127)] + list(MORE):
    advance = round(font.getlength(c))
    if x + advance + 3 > W:
        x, y = 0, y + LINE
    d.text((x + 1, y + 19), c, 255, font, "ls")
    glyphs.append((x, y, advance))
    x += advance + 3
y += LINE
x = 0
shapes = {}


def shape(name, w, h, draw):
    """draw(d, s): in a picture s times as large."""
    global x
    big = Image.new("L", (w * 8, h * 8))
    draw(ImageDraw.Draw(big), 8)
    img.paste(big.resize((w, h), Image.BOX), (x, y))
    shapes[name] = (x, y)
    x += w + 2


def disc(r):
    return lambda d, s: d.ellipse((0, 0, 2 * r * s - 1, 2 * r * s - 1), 255)


def star(r):
    return lambda d, s: d.polygon([(r * s + (r if i % 2 == 0 else r * 0.42) * s * math.sin(i * math.pi / 5),
                                    r * s * 1.05 - (r if i % 2 == 0 else r * 0.42) * s * math.cos(i * math.pi / 5)) for i in range(10)], 255)


shape("WHITE", 4, 4, lambda d, s: d.rectangle((0, 0, 4 * s, 4 * s), 255))
shape("DISC44", 44, 44, disc(22))
shape("DISC34", 34, 34, disc(17))
shape("DISC12", 24, 24, disc(12))
shape("DISC9", 18, 18, disc(9))
shape("DISC6", 12, 12, disc(6))
shape("STAR", 12, 12, star(6))
shape("SLANT", 12, 36, lambda d, s: d.polygon([(12 * s, 0), (12 * s, 36 * s), (0, 36 * s)], 255))  # the left end of a band; the right one:
shape("SLANT_END", 12, 36, lambda d, s: d.polygon([(0, 0), (12 * s, 0), (0, 36 * s)], 255))
shape("LESS", 8, 14, lambda d, s: d.polygon([(8 * s, 0), (8 * s, 14 * s), (0, 7 * s)], 255))
shape("MORE", 8, 14, lambda d, s: d.polygon([(0, 0), (0, 14 * s), (8 * s, 7 * s)], 255))
assert x <= W
x, y = 0, y + 46
big = []
for name, size, letters in BIG:
    f = ImageFont.truetype(os.path.join(HERE, "..", "third_party", "fonts", "anton", "Anton-Regular.ttf"), size)
    high = round(size * 1.3)
    for c in sorted(set(letters)):
        advance = round(f.getlength(c))
        if x + advance + 3 > W:
            x, y = 0, y + high
        d.text((x + 1, y + round(size * 1.05)), c, 255, f, "ls")
        big.append((name, ord(c), x, y, advance))
        x += advance + 3
    x, y = 0, y + high
assert y <= H, y
data = "".join("%X" % ((v + 8) // 17) for v in img.tobytes())
with open(os.path.join(HERE, "ps3panel_font.h"), "w", newline="\n") as f:
    f.write("/* Made by make_panel_font.py: DejaVu Sans Condensed at %d pixels and Anton (port/third_party/fonts, with their LICENSE). */\n" % SIZE)
    f.write("enum { FONT_LINE = %d };\n" % LINE)
    f.write("enum { %s };\n" % ", ".join("%s = %d << 16 | %d" % (n, *p) for n, p in shapes.items()))
    f.write("static const uint16_t kMore[] = {%s}; /* after the 95 of ASCII */\n" % ", ".join("0x%X" % ord(c) for c in MORE))
    f.write("static const struct { uint16_t x; uint8_t y, w; } kGlyph[] = {\n")
    for i in range(0, len(glyphs), 10):
        f.write("    " + " ".join("{%d, %d, %d}," % g for g in glyphs[i:i + 10]) + "\n")
    f.write("};\nenum { %s };\n" % ", ".join("%s, %s_LINE = %d" % (n, n, round(size * 1.3)) if i == 0 else "%s = %d, %s_LINE = %d" % (n, i, n, round(size * 1.3)) for i, (n, size, _) in enumerate(BIG)))
    f.write("static const struct { uint8_t font; uint16_t c, x; uint8_t y, w; } kBig[] = {\n")
    for i in range(0, len(big), 8):
        f.write("    " + " ".join("{%s, 0x%X, %d, %d, %d}," % g for g in big[i:i + 8]) + "\n")
    f.write("};\nstatic const char kFont[] =\n")
    f.write("\n".join('    "%s"' % data[i:i + 128] for i in range(0, len(data), 128)) + ";\n")
