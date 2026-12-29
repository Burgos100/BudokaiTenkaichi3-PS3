#!/usr/bin/env python3
"""The PS3's tools/make_state.py: which parts of the linked program are the game's own variables, for online play to
save and restore (port/ps3/ps3state.c). A console program has no list beside it, so the list is written into the program
itself: gPortStateRanges, pairs of an address and a size, ended by a zero.

Called by ps3link.py after a link. Alone, it only prints the list and its largest objects: python3 ps3state.py --show"""
import bisect, itertools, pathlib, re, struct, sys

# make_state.py's PORT_STATE: the port's own files whose variables are part of what the game goes through
PORT_STATE = {"headless", "mathf_pc", "plat_file", "plat_libm", "plat_mc", "plat_mem", "plat_sndstate", "plat_stub",
              "plat_sys", "softfloat_ps2", "gs_marker", "ps3session"}
WRITABLE = (".data", ".bss", ".sdata", ".sbss", ".tbss", ".tdata")
ROOM = 512  # pairs in gPortStateRanges


def is_game(obj):
    p = pathlib.Path(obj.split("(")[0])
    if p.parent.name == "obj_ps3_data":
        return True
    if p.parent.name == "ps3":
        return p.stem in PORT_STATE
    if p.parent.name != "obj_ps3" or p.name.startswith("p_port_third_party"):
        return False
    return not p.name.startswith("p_port_src_") or p.stem[len("p_port_src_"):] in PORT_STATE


def sections(text):
    """GNU ld's map: every input section of the writable output sections, as (address, end, object)."""
    out, lines, i = None, text[text.index("Linker script and memory map"):].splitlines(), 0
    while i < len(lines):
        line = lines[i]
        i += 1
        m = re.match(r"(\.[A-Za-z0-9_.]+|COMMON)\b", line)
        if m:
            out = m.group(1)
            continue
        if not line.startswith(" ") or line.startswith("  "):
            continue
        parts = line.split()
        if len(parts) == 1 and i < len(lines):
            parts += lines[i].split()
            i += 1
        if len(parts) < 4 or not parts[1].startswith("0x") or not parts[2].startswith("0x"):
            continue
        if out is None or not out.startswith(WRITABLE):
            continue
        addr, size = int(parts[1], 16), int(parts[2], 16)
        if addr and size:
            yield addr, addr + size, " ".join(parts[3:])


def ranges(text):
    game, others = [], []
    for a, b, obj in sections(text):
        (game if is_game(obj) else others).append((a, b))
    game.sort()
    others.sort()
    starts, reach = [a for a, _ in others], list(itertools.accumulate((b for _, b in others), max))
    merged = []
    for a, b in game:  # joined over an alignment gap, never over anything of the port's own (make_state.py says why)
        if merged and a <= merged[-1][1] + 64 and not ((n := bisect.bisect_left(starts, a)) and reach[n - 1] > merged[-1][1]):
            merged[-1][1] = max(merged[-1][1], b)
        else:
            merged.append([a, b])
    return merged


def write(exe, text):
    merged = ranges(text)
    assert 0 < len(merged) < ROOM, f"{len(merged)} ranges: gPortStateRanges holds {ROOM - 1}"
    at = int(re.search(r"^\s+0x([0-9a-f]+)\s+gPortStateRanges\s*$", text, re.M).group(1), 16)
    data = bytearray(exe.read_bytes())
    phoff, phsize, phnum = struct.unpack_from(">Q", data, 32)[0], *struct.unpack_from(">HH", data, 54)
    for k in range(phnum):
        kind, _, offset, va, _, filesz = struct.unpack_from(">IIQQQQ", data, phoff + k * phsize)
        if kind == 1 and va <= at and at + ROOM * 8 <= va + filesz:
            break
    else:
        raise SystemExit("ps3state: gPortStateRanges is not in the program's file")
    pairs = [v for a, b in merged for v in (a, b - a)]
    data[offset + at - va:offset + at - va + ROOM * 8] = struct.pack(f">{ROOM * 2}I", *pairs, *[0] * (ROOM * 2 - len(pairs)))
    exe.write_bytes(data)
    print(f"state: {len(merged)} ranges of game variables, {sum(b - a for a, b in merged):,} bytes")


if __name__ == "__main__":
    text = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else "port/build/ps3/bt3.map").read_text(errors="replace")
    merged = ranges(text)
    print(len(merged), "ranges,", sum(b - a for a, b in merged), "bytes")
    by = {}
    for a, b, obj in sections(text):
        by[(is_game(obj), pathlib.Path(obj).name)] = by.get((is_game(obj), pathlib.Path(obj).name), 0) + b - a
    for game in (True, False):
        print("game" if game else "port")
        for (g, name), size in sorted(by.items(), key=lambda x: -x[1]):
            if g == game and size > 2000:
                print(f"  {size:>10,} {name}")
