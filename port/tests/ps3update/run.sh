#!/usr/bin/env bash
# The in-game update without its network (test.c). Needs the images bt3-ps3 (its headers) and bt3-test-be.
set -eo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
command -v cygpath >/dev/null && root="$(cygpath -m "$root")"
export MSYS_NO_PATHCONV=1
git -C "$root" show ps3-v0.1.4:port/ps3/ps3update.c |
docker run --rm -i bt3-ps3 bash -e -c 'cd "$PS3DEV"; cat > ps3update-old.c; tar c ps3update-old.c ppu/include portlibs/ppu/include/curl portlibs/ppu/include/mbedtls' |
docker run --rm -i -v "$root:/repo:ro" bt3-test-be bash -e -c '
mkdir /tmp/t /tmp/r; tar x -C /tmp; cd /tmp/r
cp -r /repo/port/tools /tmp/t/tools; mkdir -p /tmp/t/port/ps3; mv /tmp/t/tools /tmp/t/port/tools
cp /repo/port/ps3/*.h /tmp/t/port/ps3/
printf "new boot" > EBOOT.BIN; printf "new data" > EBOOT.BIN.dat
python3 /tmp/t/port/tools/update_key.py generate --out key > /dev/null
sed -i "s/KEY \"[0-9a-f]*\"/KEY \"$(python3 /tmp/t/port/tools/update_key.py public --key-file key)\"/" /tmp/t/port/ps3/ps3update_key.h
printf "Una prueba, con tilde: ñandú\nOtro cambio.\n" > es.txt
printf "A test with two notes.\nAnother change.\n" > en.txt
release() { python3 /tmp/t/port/tools/ps3release.py . --key-file key --version 0.2.0 --news-es es.txt --news-en en.txt; }
release
sed "s/Otro cambio/Otro texto/" ps3-update.txt > changed
python3 -c "
from pathlib import Path
from base64 import b64decode
import sys
sys.path.insert(0, \"/tmp/t/port/tools\")
from update_key import sign
body = Path(\"ps3-update.txt\").read_bytes().split(b\"news-es \", 1)[0]
seed = b64decode(Path(\"key\").read_text().strip())
Path(\"legacy\").write_bytes(body + b\"sig \" + sign(seed, body).hex().encode() + b\"\\n\")
"
mkdir /tmp/c; cp /repo/port/ps3/*.[ch] /tmp/c/; cp /tmp/t/port/ps3/ps3update_key.h /tmp/c/
mkdir -p /tmp/w/port/tests/ps3update /tmp/w/port/ps3; cp /tmp/c/* /tmp/w/port/ps3/; cp /repo/port/tests/ps3update/test.c /tmp/w/port/tests/ps3update/
cp /tmp/ps3update-old.c /tmp/w/port/ps3/
for reader in new old; do
    flags=
    [ "$reader" != old ] || flags=-DOLD_READER
    powerpc64-linux-gnu-gcc $flags -mabi=elfv1 -static -O1 -Wall -Wno-unused-function -I/repo/port/include -I/tmp/w/port/ps3 -idirafter /tmp/ppu/include -idirafter /tmp/portlibs/ppu/include \
        /tmp/w/port/tests/ps3update/test.c /repo/port/src/gs/update_crypto.c /repo/port/src/gs/update_monocypher.c -o test
    qemu-ppc64 ./test ps3-update.txt changed legacy
done
python3 -c "print(\"ñ\" * 2100)" >> es.txt
if release; then
    echo "accepted notes larger than the manifest limit" >&2
    exit 1
fi'
