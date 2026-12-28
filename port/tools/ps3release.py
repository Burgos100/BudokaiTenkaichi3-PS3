#!/usr/bin/env python3
"""ps3-update.txt: what the installed game reads to update itself (port/ps3/ps3update.c), signed.

    python3 port/tools/ps3release.py <folder> --key-file <file> --news "One line, 95 bytes at most"

<folder> has the EBOOT.BIN (the package's, NPDRM) and EBOOT.BIN.dat of the release; the text is written beside them, and
the three are attached to the release ps3-v<version of port/ps3/ps3version.h>. The key: port/tools/update_key.py generate.
"""
import argparse, hashlib, pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "port/tools"))
import update_key  # noqa: E402

p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
p.add_argument("folder", type=pathlib.Path)
p.add_argument("--key-file", required=True)
p.add_argument("--news", required=True)
p.add_argument("--version", help="for a test: another number")
p.add_argument("--any-key", action="store_true", help="for a test: a key that is not the game's")
args = p.parse_args()

version = args.version or re.search(r'PS3_VERSION "(\d+\.\d+\.\d+)"', (ROOT / "port/ps3/ps3version.h").read_text())[1]
seed = update_key.load_seed(args)
public = re.search(r'PS3_UPDATE_KEY "([0-9a-f]{64})"', (ROOT / "port/ps3/ps3update_key.h").read_text())[1]
if update_key.public_key(seed).hex() != public and not args.any_key:
    sys.exit("this key is not the one in port/ps3/ps3update_key.h: no console would take the update")
news = args.news.strip()
if not news or "\n" in news or len(news.encode()) > 95:
    sys.exit("the news are one line of 95 bytes at most")
text = f"bt3-ps3 1\nversion {version}\ntag ps3-v{version}\nnews {news}\n"
for name in ("EBOOT.BIN", "EBOOT.BIN.dat"):
    data = (args.folder / name).read_bytes()
    text += f"{name} {len(data)} {hashlib.sha256(data).hexdigest()}\n"
out = args.folder / "ps3-update.txt"
out.write_bytes(text.encode() + b"sig " + update_key.sign(seed, text.encode()).hex().encode() + b"\n")
print(f"{out}: version {version}")
