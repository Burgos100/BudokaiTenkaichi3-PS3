#!/usr/bin/env bash
# The pad and panel tests, on big-endian PPC64 with the PS3 headers.
set -eo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
command -v cygpath >/dev/null && root="$(cygpath -m "$root")"
export MSYS_NO_PATHCONV=1
docker run --rm bt3-ps3 bash -c 'cd "$PS3DEV"; tar c ppu/include' |
docker run --rm -i -v "$root:/repo:ro" -w /repo bt3-test-be bash -e -c '
tar x -C /tmp
powerpc64-linux-gnu-gcc -static -O1 -Wall -Iport/include -Iport/ps3 -Iinclude -idirafter /tmp/ppu/include \
    port/ps3/pad_test.c -lm -o /tmp/padtest
ulimit -c 0
qemu-ppc64 /tmp/padtest'
