#!/usr/bin/env python3
"""Builds the letters of the online menus (ps3tbo.c), in the fonts that the PC's have (port/third_party/fonts, with their
licences): tbo_font.png, which ps3tboart.py packs in EBOOT.BIN.dat, and ps3tbo_font.h, where each letter is in it.
In the picture, red is the letter, green the letter with its outline and blue the wider one of a heading."""
import math
import os
from PIL import Image, ImageChops, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONTS = os.path.join(HERE, "..", "third_party", "fonts")
KINDS = [("fira/FiraSansCondensed-Bold.ttf", 4.6), ("dejavu/DejaVuSansCondensed.ttf", 2.2)]  # headings and buttons; the hosts' talk
CAP, PAD, BASE, LINE, OUTLINE, W, S = 36, 8, 56, 78, 2.2, 1280, 4
CHARS = [chr(c) for c in list(range(32, 127)) + list(range(0xA1, 0x100))]


def wider(img, r):
    """The brightest of the disc of radius r round each pixel."""
    out = img
    for dy in range(-int(r), int(r) + 1):
        half = int(math.sqrt(r * r - dy * dy))
        row, reach = img, 0
        while reach < half:  # doubling what each step covers
            step = min(half - reach, max(1, reach))
            row = ImageChops.lighter(ImageChops.offset(row, step, 0), ImageChops.offset(row, -step, 0)) if reach else \
                ImageChops.lighter(img, ImageChops.lighter(ImageChops.offset(img, 1, 0), ImageChops.offset(img, -1, 0)))
            reach += step
        out = ImageChops.lighter(out, ImageChops.offset(row, 0, dy))
    return out


sheet, tables, x, y = Image.new("RGB", (W, 1080)), [], 0, 0
for name, rim in KINDS:
    path = os.path.join(FONTS, *name.split("/"))
    box = ImageFont.truetype(path, 1000).getbbox("H", anchor="ls")
    font = ImageFont.truetype(path, round(CAP * S * 1000 / -box[1]))
    table = []
    for c in CHARS:
        advance = round(font.getlength(c) / S)
        w = advance + 2 * PAD
        if x + w > W:
            x, y = 0, y + LINE
        big = Image.new("L", (w * S, LINE * S))
        ImageDraw.Draw(big).text((PAD * S, BASE * S), c, 255, font, "ls")
        sheet.paste(Image.merge("RGB", [i.resize((w, LINE), Image.BOX) for i in (big, wider(big, OUTLINE * S), wider(big, rim * S))]), (x, y))
        table.append((x, y, advance))
        x += w
    tables.append(table)
assert y + LINE <= 1080
sheet.crop((0, 0, W, y + LINE)).save(os.path.join(HERE, "tbo_font.png"), optimize=True)
with open(os.path.join(HERE, "ps3tbo_font.h"), "w", newline="\n") as f:
    f.write("/* Made by make_tbo_font.py: Fira Sans Condensed Bold and DejaVu Sans Condensed (port/third_party/fonts, with their licences). */\n")
    f.write("enum { CAP = %d, PAD = %d, BASE = %d, LINE_H = %d, SHEET_W = %d, SHEET_H = %d };\n" % (CAP, PAD, BASE, LINE, W, y + LINE))
    f.write("/* ASCII from the space, then U+00A1 to U+00FF: the place of its cell, PAD wider than its advance at each side */\n")
    f.write("static const struct { uint16_t x, y, w; } kGlyph[%d][%d] = {\n" % (len(KINDS), len(CHARS)))
    for table in tables:
        f.write("    {\n")
        for i in range(0, len(table), 10):
            f.write("        " + " ".join("{%d, %d, %d}," % g for g in table[i:i + 10]) + "\n")
        f.write("    },\n")
    f.write("};\n")
