#!/usr/bin/env bash
# Run on Linux (including a Linux Docker container) or in MSYS2 UCRT64.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=port/build/ps3make
mkdir -p "$out"
awk '
    /"(title|text)"[[:space:]]*:/ {
        s = $0
        sub(/^.*"(title|text)"[[:space:]]*:[[:space:]]*"/, "", s)
        sub(/".*$/, "", s)
        if (s !~ /^[A-Za-z0-9 -]+$/) exit 1
        if (!seen[s]++) print "\"" s "\\n\""
    }
    END { if (!seen["Back"]) print "\"Back\\n\"" }
' port/ps3/bt3_menu.json > "$out/ps3make_labels.inc"

build() {
    local cc=$1 cxx=$2 name=$3
    shift 3
    "$cc" -O2 -Dmain=Make_Menu_Font -Dfopen=ps3make_fopen -c port/tools/make_menu_font.c -o "$out/$name.o"
    "$cxx" -std=c++17 -O2 -static "$@" -I"$out" port/setup/ps3make.cpp port/setup/ps3pkg.cpp \
        "$out/$name.o" -o "$out/$name"
}

case "$(uname -s)" in
    MINGW*|MSYS*|UCRT*) build gcc g++ bt3-crear-pkg.exe -municode ;;
    *)
        build gcc g++ bt3-crear-pkg
        build x86_64-w64-mingw32-gcc x86_64-w64-mingw32-g++ bt3-crear-pkg.exe -municode
        ;;
esac
