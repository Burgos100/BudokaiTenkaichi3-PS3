#!/usr/bin/env bash
# Check the sidecar on a big-endian PPU using the PS3's zlib and QEMU user mode.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
command -v cygpath >/dev/null && root="$(cygpath -m "$root")"
export MSYS_NO_PATHCONV=1
docker run --rm -v "$root:/repo:ro" bt3-ps3 bash -ec '
    cp /repo/port/build/ps3/EBOOT.BIN.dat /tmp/art.dat
    printf "BT3D\0\0\0\0\0\0\0\0\0\0\0\0" > /tmp/legacy.dat
    ppu-gcc -std=gnu11 -O2 -mstrict-align -DPORT_PS3 -I/repo/include -I/repo/port/ps3 \
        -I"$PS3DEV/portlibs/ppu/include" -c /repo/port/ps3/ps3tbo_data.c -o /tmp/data.o
    ppu-gcc -std=gnu11 -O2 -DPORT_PS3 -I/repo/include -I/repo/port/ps3 \
        -c /repo/port/tests/ps3tbo/test.c -o /tmp/test.o
    cp "$PS3DEV/portlibs/ppu/lib/libz.a" /tmp/libppu-z.a
    tar -C /tmp -cf - art.dat legacy.dat data.o test.o libppu-z.a
' | docker run --rm -i bt3-test-be bash -ec '
    cd /tmp
    tar -xf -
    powerpc64-linux-gnu-objcopy -R .gnu.attributes data.o
    powerpc64-linux-gnu-objcopy -R .gnu.attributes test.o
    cat > compat.c <<C
#include <stdio.h>
#include <stdlib.h>
void *__getreent(void) { static long reent[128]; return reent; }
void __assert_func(const char *file, int line, const char *fn, const char *expr) {
    fprintf(stderr, "%s:%d: %s: %s\\n", file, line, fn, expr);
    abort();
}
C
    powerpc64-linux-gnu-gcc -mabi=elfv1 -static -Wl,--no-warn-mismatch compat.c data.o test.o libppu-z.a -o test
    qemu-ppc64 -cpu power8 ./test art.dat legacy.dat
'
