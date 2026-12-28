#!/usr/bin/env python3
"""Make DATA/PZS3ES1.AFS, the Spanish menus, HUD and story text of the PS3 build, from the player's own discs.

    python3 port/tools/ps3_spanish.py <European .iso, SLES-54945> <the USA disc's DATA folder> [output [entries]]

The European disc has a set of the USA's text archives in every language, with the same sections in the same order.
The game opens these in place of its own (port/src/plat_file.c, which has the same list of entries).
For a USA disc that somebody has translated already, name the entries that are still in English (4,449,...): only
those come from the European disc, and the game keeps the disc's own names of the techniques.
"""
import pathlib
import struct
import sys

import extract_eu

ENTRIES = [4, 5, *range(448, 479), *range(560, 610)]  # of PZS3US1.AFS; plat_file.c: spanish_entry
BOOT, TITLE, LOGOS = 4, 449, 473
SECTOR = 2048


def european(entry):
    """The Spanish entry of PZS3EU1.AFS (port/src/gs/ui_text_extract.c: ut_collect)."""
    return entry if entry == BOOT else 6 if entry == 5 else 706 + entry - 560 if entry >= 560 else 482 + entry - 448


def sections(blob):
    count = struct.unpack_from("<I", blob)[0]
    at = struct.unpack_from(f"<{count + 1}I", blob, 4)
    if at[0] < 4 * (count + 2) or list(at) != sorted(at) or at[-1] > len(blob):
        raise ValueError("an archive entry is not the pack expected")
    return blob[4 * (count + 2):at[0]], [blob[a:b] for a, b in zip(at, at[1:])]


def join(gap, parts):
    at = [4 * (len(parts) + 2) + len(gap)]
    for part in parts:
        at.append(at[-1] + len(part))
    return struct.pack(f"<{len(at) + 1}I", len(parts), *at) + gap + b"".join(parts)


def blocks(packed):
    """(packed bytes, unpacked bytes) of each block of a packed section (src/sys/bpe: byte pairs)."""
    size, length = struct.unpack_from("<II", packed)
    at, end, out = 8, 8 + length, []
    while at < end:
        start, left, right, ch = at, list(range(256)), [0] * 256, 0
        while ch < 256:
            count, at = packed[at], at + 1
            if count > 127:
                ch, count = ch + count - 127, 0
            if ch == 256:
                break
            for _ in range(count + 1):
                left[ch], at = packed[at], at + 1
                if left[ch] != ch:
                    right[ch], at = packed[at], at + 1
                ch += 1
        length, at = packed[at] * 256 + packed[at + 1], at + 2
        plain = bytearray()
        for value in packed[at:at + length]:
            stack = [value]
            while stack:
                value = stack.pop()
                if left[value] == value:
                    plain.append(value)
                else:
                    stack += [right[value], left[value]]
        at += length
        out.append((packed[start:at], bytes(plain)))
    if at != end or sum(len(plain) for _, plain in out) != size:
        raise ValueError("a packed section is damaged")
    return out


def literal(plain):
    """The same bytes as blocks that pair nothing."""
    parts = (plain[at:at + 0x4000] for at in range(0, len(plain), 0x4000))
    return b"".join(b"\xff\x80\xfe" + struct.pack(">H", len(part)) + part for part in parts)


def unpack(packed):
    return b"".join(plain for _, plain in blocks(packed))


def with_last(packed, last):
    """A packed pack whose last section is empty, with `last` in it. Only the block with the table is packed anew."""
    (_, first), *rest = blocks(packed)
    size = struct.unpack_from("<I", packed)[0]
    count = struct.unpack_from("<I", first)[0]
    if struct.unpack_from("<II", first, 4 * count) != (size, size):
        raise ValueError("the European title screen is not the one expected")
    first = first[:4 * (count + 1)] + struct.pack("<I", size + len(last)) + first[4 * (count + 2):]
    body = literal(first) + b"".join(raw for raw, _ in rest) + literal(last)
    body = struct.pack("<II", size + len(last), len(body)) + body
    return body + bytes(-len(body) % 64)


def make(entry, usa, eu):
    if entry not in (BOOT, TITLE, LOGOS):
        return eu
    gap, ours = sections(usa)
    theirs = sections(eu)[1]
    if entry == BOOT:  # the same fonts, then three warnings about the controller in each of five languages
        return join(gap, ours[:8] + theirs[11:14])
    if entry == LOGOS:  # the European disc has other logos, elsewhere
        return join(gap, theirs[:2] + ours[2:])
    logo = sections(unpack(ours[0]))[1][-1]
    return join(gap, [with_last(theirs[0], logo)] + theirs[1:])


def archive(file, base):
    file.seek(base)
    magic, count = struct.unpack("<4sI", file.read(8))
    if magic != b"AFS\0":
        raise ValueError("no AFS archive")
    table = file.read(count * 8)

    def entry(index):
        at, size = struct.unpack_from("<II", table, index * 8)
        file.seek(base + at)
        blob = file.read(size)
        if len(blob) != size:
            raise ValueError("an archive is cut short")
        return blob
    return entry


def main(argv):
    if len(argv) not in (2, 3, 4):
        sys.exit(__doc__)
    data = pathlib.Path(argv[1])
    out = pathlib.Path(argv[2]) if len(argv) > 2 else data / "PZS3ES1.AFS"
    wanted = [int(entry) for entry in argv[3].split(",")] if len(argv) == 4 else ENTRIES
    if not set(wanted) <= set(ENTRIES):
        raise ValueError("no such entry of text")
    with open(argv[0], "rb") as disc, open(data / "PZS3US1.AFS", "rb") as ours:
        place = extract_eu.iso_file(disc, "DATA/PZS3EU1.AFS")
        if extract_eu.iso_file(disc, "SLES_549.45") is None or place is None:
            raise ValueError("this is not the European disc (SLES-54945)")
        usa, eu = archive(ours, 0), archive(disc, place[0])
        made = [make(entry, usa(entry), eu(european(entry))) if entry in wanted else usa(entry) for entry in ENTRIES]
    if len(argv) == 4:
        made.append(b"")  # plat_file.c: Port_SpanishSkills
    head, at = struct.pack("<4sI", b"AFS\0", len(made)), SECTOR
    for blob in made:
        head += struct.pack("<II", at, len(blob))
        at += (len(blob) + SECTOR - 1) // SECTOR * SECTOR
    part = out.with_suffix(".part")
    with open(part, "wb") as file:
        file.write(head.ljust(SECTOR, b"\0"))
        for blob in made:
            file.write(blob + bytes(-len(blob) % SECTOR))
    part.replace(out)
    print(f"{out}: {len(made)} entries, {at / 1e6:.1f} MB")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, ValueError) as error:
        sys.exit(f"ps3_spanish: {error}")
