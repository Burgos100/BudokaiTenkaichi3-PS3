#!/usr/bin/env python3
"""The movie decoder (port/src/plat_mpeg2.c) against ffmpeg, on streams made here like the two kinds of disc:
intra pictures only (the original) and I, P and B pictures (dubbed in Latin America). Needs gcc, ffmpeg and numpy.
    python port/tests/mpeg2/check.py [a movie of your own .PSS]"""
import pathlib, subprocess, sys, tempfile
import numpy as np

SOURCE = pathlib.Path(__file__).resolve().parents[2] / "src/plat_mpeg2.c"
COMMON = ["-c:v", "mpeg2video", "-pix_fmt", "yuv420p", "-intra_vlc", "1", "-non_linear_quant", "1", "-qmax", "28", "-qscale:v", "3", "-f", "vob"]
KINDS = {"intra": ["-g", "1", "-dc", "8"], "ipb": ["-g", "15", "-bf", "2", "-dc", "10"], "ip": ["-g", "12", "-bf", "0", "-dc", "9"]}


def ffmpeg(*args):
    subprocess.run(["ffmpeg", "-v", "error", "-y", *map(str, args)], check=True)


with tempfile.TemporaryDirectory() as tmp:
    tmp = pathlib.Path(tmp)
    program = tmp / "decoder.exe"
    subprocess.run(["gcc", "-O2", "-DMPEG2_TEST", str(SOURCE), "-o", str(program)], check=True)
    movies = {name: pathlib.Path(name) for name in sys.argv[1:]}
    if not movies:
        for name, options in KINDS.items():
            movies[name] = tmp / (name + ".pss")
            ffmpeg("-f", "lavfi", "-i", "testsrc2=s=512x448:r=30000/1001,rotate=t/3", "-frames:v", 60, *options, *COMMON, movies[name])
    for name, movie in movies.items():
        subprocess.run([str(program), str(movie), str(tmp / "ours"), "300"], check=True, stdout=subprocess.DEVNULL)
        ffmpeg("-i", movie, "-map", "0:v", "-frames:v", 300, "-fps_mode", "passthrough", "-f", "rawvideo", "-pix_fmt", "yuv420p", tmp / "theirs")
        ours, theirs = (np.fromfile(tmp / f, np.uint8).astype(np.int16) for f in ("ours", "theirs"))
        assert ours.size == theirs.size, f"{name}: {ours.size} bytes, ffmpeg {theirs.size}"
        worst = int(np.abs(ours - theirs).max())
        print(f"{name}: {ours.size // (512 * 448 * 3 // 2)} pictures, {worst} at worst")
        assert worst <= 6, name
    if not sys.argv[1:]: # a movie larger than the player's picture is not shown; one that changes its size goes on
        ffmpeg("-f", "lavfi", "-i", "testsrc2=s=528x448:r=30", "-frames:v", 5, *KINDS["ip"], *COMMON, tmp / "wide.pss")
        ffmpeg("-f", "lavfi", "-i", "testsrc2=s=320x240:r=30", "-frames:v", 5, *KINDS["ip"], *COMMON, tmp / "small.pss")
        (tmp / "two.pss").write_bytes(movies["ipb"].read_bytes() + (tmp / "small.pss").read_bytes())
        for name, pictures in ("wide", 0), ("two", 65):
            subprocess.run([str(program), str(tmp / (name + ".pss")), str(tmp / "ours"), "300"], check=True, stdout=subprocess.DEVNULL)
            assert (tmp / "ours").stat().st_size == pictures * 512 * 448 * 3 // 2, name
print("mpeg2: ok")
