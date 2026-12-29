#!/usr/bin/env python3
"""ps3-update.txt: what the installed game reads to update itself (port/ps3/ps3update.c), signed.

    python3 port/tools/ps3release.py <folder> --key-file <file> --news-es es.txt --news-en en.txt

Each UTF-8 file has one bullet per non-empty line. The first Spanish line is also the short
notice for older versions, unless overridden with --news (one line, at most 95 bytes).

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
p.add_argument("--news-es", required=True, type=pathlib.Path)
p.add_argument("--news-en", required=True, type=pathlib.Path)
p.add_argument("--news")
p.add_argument("--version", help="for a test: another number")
p.add_argument("--any-key", action="store_true", help="for a test: a key that is not the game's")
args = p.parse_args()

def bullets(path):
    lines = [" ".join(line.split()) for line in path.read_text(encoding="utf-8-sig").splitlines()]
    lines = [line for line in lines if line]
    if not lines or any(not char.isprintable() for line in lines for char in line):
        sys.exit(f"{path}: provide at least one line of printable text")
    return lines


es, en = bullets(args.news_es), bullets(args.news_en)
first = es[0].encode()
news = args.news.strip() if args.news is not None else (
    es[0] if len(first) <= 95 else first[:92].decode("utf-8", errors="ignore").rstrip() + "..."
)
if not news or not news.isprintable() or len(news.encode()) > 95:
    sys.exit("the news are one line of 95 bytes at most")
version = args.version or re.search(r'PS3_VERSION "(\d+\.\d+\.\d+)"', (ROOT / "port/ps3/ps3version.h").read_text())[1]
text = f"bt3-ps3 1\nversion {version}\ntag ps3-v{version}\nnews {news}\n"
for name in ("EBOOT.BIN", "EBOOT.BIN.dat"):
    data = (args.folder / name).read_bytes()
    text += f"{name} {len(data)} {hashlib.sha256(data).hexdigest()}\n"
text += "".join(f"news-{lang} {line}\n" for lang, lines in (("es", es), ("en", en)) for line in lines)
body = text.encode()
if len(body) + len(b"sig ") + 128 + 1 > 4096:
    sys.exit("ps3-update.txt would exceed 4096 bytes, shorten the release notes")
seed = update_key.load_seed(args)
public = re.search(r'PS3_UPDATE_KEY "([0-9a-f]{64})"', (ROOT / "port/ps3/ps3update_key.h").read_text())[1]
if update_key.public_key(seed).hex() != public and not args.any_key:
    sys.exit("this key is not the one in port/ps3/ps3update_key.h: no console would take the update")
out = args.folder / "ps3-update.txt"
out.write_bytes(body + b"sig " + update_key.sign(seed, body).hex().encode() + b"\n")
print(f"{out}: version {version}")
