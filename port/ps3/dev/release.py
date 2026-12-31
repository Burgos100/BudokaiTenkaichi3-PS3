#!/usr/bin/env python3
"""The files of a release of the PS3 port, in port/build/ps3/release: the two archives for the players (Windows and Linux)
and what the installed game updates itself from. Nothing of the disc is in them.

    bash port/ps3/dev/build.sh pkg          the game (port/build/ps3/pkg)
    docker run --rm -v "$PWD:/src" bt3-ps3make bash port/setup/ps3make.sh     bt3-make-pkg for both systems (port/setup/Dockerfile)
    python3 port/ps3/dev/release.py --key-file <file> --news-es es.txt --news-en en.txt

The release's tag is ps3-v<version> (port/ps3/ps3version.h), and it has to be GitHub's latest: that is the one the game asks for.
"""
import argparse, pathlib, re, shutil, subprocess, sys, zipfile

ROOT = pathlib.Path(__file__).resolve().parents[3]
OUT, GAME, TOOL = (ROOT / "port/build" / d for d in ("ps3/release", "ps3/pkg", "ps3make"))
GAME_FILES = ["PARAM.SFO", "ICON0.PNG", "USRDIR/EBOOT.BIN", "USRDIR/EBOOT.BIN.dat", "USRDIR/ICON0.PNG", "USRDIR/bt3_settings.txt"]
LICENCES = {"LICENSE": "LICENSE", "LICENSE-MIT": "LICENSE-MIT", "THIRD-PARTY.txt": "port/ps3/release/THIRD-PARTY.txt",
            "LICENSE-APACHE": "port/ps3/release/LICENSE-APACHE", "LICENSE-DEJAVU": "port/third_party/fonts/dejavu/LICENSE",
            "LICENSE-SDL3": "port/third_party/sdl3/LICENSE.txt", "LICENSE-IMGUI": "port/third_party/imgui/LICENSE.txt",
            "LICENSE-ANTON": "port/third_party/fonts/anton/LICENSE", "CREDITS-ONLINE-MENU.md": "port/tbo/ui/CREDITS.md",
            "COPYING.NEWLIB": "port/third_party/newlib_libm/COPYING.NEWLIB", "LICENCE-MONOCYPHER.md": "port/third_party/monocypher/LICENCE.md"}

p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
p.add_argument("--key-file", required=True)
p.add_argument("--news-es", required=True)
p.add_argument("--news-en", required=True)
p.add_argument("--news", help="override the short notice for older versions")
args = p.parse_args()
version = re.search(r'PS3_VERSION "(\d+\.\d+\.\d+)"', (ROOT / "port/ps3/ps3version.h").read_text())[1]

extra = {f.relative_to(GAME).as_posix() for f in GAME.rglob("*") if f.is_file()} - set(GAME_FILES)
if extra:
    sys.exit(f"{GAME} has files a release must not: {sorted(extra)}")
shutil.rmtree(OUT, ignore_errors=True)
OUT.mkdir(parents=True)
guide = (ROOT / "port/ps3/release/README.txt").read_text(encoding="utf-8").replace("@VERSION@", version)
for system, program in (("windows", "bt3-make-pkg.exe"), ("linux", "bt3-make-pkg")):
    name = f"BT3-PS3-{version}-{system}"
    with zipfile.ZipFile(OUT / f"{name}.zip", "w", zipfile.ZIP_DEFLATED) as z:
        def add(path, data, mode=0o644):
            i = zipfile.ZipInfo(f"{name}/{path}", (2026, 1, 1, 0, 0, 0))
            i.create_system, i.external_attr, i.compress_type = 3, (0o100000 | mode) << 16, zipfile.ZIP_DEFLATED
            z.writestr(i, data)
        add(program, (TOOL / program).read_bytes(), 0o755)
        add("README.txt", ("\ufeff" + guide.replace("\n", "\r\n")).encode() if system == "windows" else guide)
        for f in GAME_FILES:
            add(f"game/{f}", (GAME / f).read_bytes())
        for f, source in LICENCES.items():
            add(f"licenses/{f}", (ROOT / source).read_bytes())
eboot = (GAME / "USRDIR/EBOOT.BIN").read_bytes()
(OUT / "EBOOT.BIN").write_bytes(eboot + bytes((0x30 - len(eboot)) % 64))  # as the package installs it (ps3pkg.cpp, size_in)
shutil.copy(GAME / "USRDIR/EBOOT.BIN.dat", OUT)
manifest = [sys.executable, ROOT / "port/tools/ps3release.py", OUT, "--key-file", args.key_file,
            "--news-es", args.news_es, "--news-en", args.news_en]
if args.news is not None:
    manifest += ["--news", args.news]
subprocess.run(manifest, check=True)
