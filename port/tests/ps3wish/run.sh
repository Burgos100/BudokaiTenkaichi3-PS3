#!/bin/bash
# bash port/tests/ps3wish/run.sh: the wish screen's wait (test.c), with this machine's compiler and no game data.
set -e
cd "$(dirname "$0")/../../.."
mkdir -p port/build
gcc -std=gnu99 -O2 -w -flto -fwhole-program -DPORT -DPORT_PS3 -Iinclude -Iport/include \
    -include port/include/port_compat.h port/tests/ps3wish/test.c -o port/build/ps3wish
port/build/ps3wish
