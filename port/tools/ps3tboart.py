"""Pack the supplied online menu pictures after the BT3D records in EBOOT.BIN.dat.

BT3T has a little-endian directory and individually zlib-compressed textures. Texture
bytes are native big-endian A8R8G8B8 (GS alpha), with rows aligned to 16 bytes.
"""
import pathlib
import re
import struct
import sys
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
ART = ROOT / "port/tbo/ui"
HEADER = ROOT / "include/menu/tbo_art.h"
LIMIT = 16 * 1024 * 1024  # ps3update.c, including the preceding BT3D records


def paeth(a, b, c):
    p = a + b - c
    da, db, dc = abs(p - a), abs(p - b), abs(p - c)
    return a if da <= db and da <= dc else b if db <= dc else c


def read_png(path):
    data = path.read_bytes()
    w, h, depth, color, compression, filt, interlace = struct.unpack_from(">IIBBBBB", data, 16)
    if (data[:16] != b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR" or depth != 8 or color not in (2, 6)
            or compression or filt or interlace):
        raise ValueError(f"{path}: expected non-interlaced 8-bit RGB or RGBA")
    chunks = bytearray()
    at = 8
    while at < len(data):
        size, kind = struct.unpack_from(">I4s", data, at)
        if kind == b"IDAT":
            chunks.extend(data[at + 8:at + 8 + size])
        at += size + 12
    raw = zlib.decompress(chunks)
    bpp = 3 if color == 2 else 4
    stride = w * bpp
    if len(raw) != h * (stride + 1):
        raise ValueError(f"{path}: invalid decompressed size")
    rows = []
    prev = bytes(stride)
    for at in range(0, len(raw), stride + 1):
        kind = raw[at]
        row = bytearray(raw[at + 1:at + 1 + stride])
        if kind == 1:
            for x in range(bpp, stride):
                row[x] = (row[x] + row[x - bpp]) & 255
        elif kind == 2:
            row = bytearray((a + b) & 255 for a, b in zip(row, prev))
        elif kind in (3, 4):
            for x in range(stride):
                a = row[x - bpp] if x >= bpp else 0
                c = prev[x - bpp] if x >= bpp else 0
                delta = (a + prev[x]) // 2 if kind == 3 else paeth(a, prev[x], c)
                row[x] = (row[x] + delta) & 255
        elif kind != 0:
            raise ValueError(f"{path}: unknown row filter {kind}")
        rows.append(row)
        prev = row
    return w, h, bpp, rows


def encode(image, divisor=1):
    w, h, bpp, rows = image
    out_w, out_h = w // divisor, h // divisor
    pitch = (out_w * 4 + 15) & ~15
    pixels = bytearray(pitch * out_h)
    for y in range(out_h):
        row = rows[y * divisor]
        out = memoryview(pixels)[y * pitch:(y + 1) * pitch]
        if divisor == 1:
            out[1:w * 4:4], out[2:w * 4:4], out[3:w * 4:4] = row[::bpp], row[1::bpp], row[2::bpp]
            out[0:w * 4:4] = bytes([128]) * w if bpp == 3 else row[3::4].translate(ALPHA)
            continue
        for x in range(out_w):
            # Box filter in premultiplied colour to avoid halos at the transparent edges.
            a = r = g = b = 0
            for yy in range(y * divisor, (y + 1) * divisor):
                row = rows[yy]
                for xx in range(x * divisor * bpp, (x + 1) * divisor * bpp, bpp):
                    alpha = row[xx + 3] if bpp == 4 else 255
                    a += alpha
                    r += row[xx] * alpha
                    g += row[xx + 1] * alpha
                    b += row[xx + 2] * alpha
            if a:
                out[x * 4:x * 4 + 4] = bytes((ALPHA[a // (divisor * divisor)], r // a, g // a, b // a))
    return out_w, out_h, zlib.compress(pixels, 6)


ALPHA = bytes((a * 128 + 127) // 255 for a in range(256))


def make_bundle():
    header = HEADER.read_text(encoding="utf-8")
    names = re.findall(r'X\(\s*\w+\s*,\s*"([^"]+)"\s*\)', header)
    frames = int(re.search(r"#define TBO_RADAR_FRAMES (\d+)", header)[1])
    entries = []
    for name in names:
        if name in ("crest", "radar"):
            entries.append(None)  # neither is requested as a single picture
        else:
            image = read_png(ART / f"{name}.png")
            entries.append(encode(image, 4 if name.startswith("btn_") else 1))
    w, h, bpp, rows = read_png(ART / "radar.png")
    if (w, h) != (11 * 220, 11 * 248):
        raise ValueError("radar.png: expected the 11 by 11 sheet used by Tb_Radar")
    for f in range(frames):
        x, y = (f % 11) * 220 * bpp, (f // 11) * 248
        entries.append(encode((220, 248, bpp, [row[x:x + 220 * bpp] for row in rows[y:y + 248]]), 2))
    entries.append(encode(read_png(ROOT / "port/ps3/tbo_font.png")))
    directory = bytearray(struct.pack("<4sI", b"BT3T", len(entries)))
    body = bytearray()
    for entry in entries:
        if entry is None:
            directory.extend(bytes(12))
        else:
            w, h, data = entry
            directory.extend(struct.pack("<IIHH", 8 + 12 * len(entries) + len(body), len(data), w, h))
            body.extend(data)
    return directory + body


def append_art(path):
    bundle = make_bundle()
    if path.stat().st_size + len(bundle) > LIMIT:
        raise ValueError("EBOOT.BIN.dat exceeds the updater's 16 MiB limit")
    with path.open("ab") as f:
        f.write(bundle)
    print(f"online menu artwork: {len(bundle):,} bytes in EBOOT.BIN.dat")


if __name__ == "__main__":
    append_art(pathlib.Path(sys.argv[1]))
