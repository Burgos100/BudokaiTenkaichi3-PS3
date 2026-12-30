#!/usr/bin/env bash
# Run inside the bt3-ps3make image (port/setup/Dockerfile).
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
    local cc=$1 cxx=$2 name=$3 prefix=$4 imgui=port/third_party/imgui
    shift 4
    local -a sdl
    local flags
    flags=$(PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig" pkg-config --static --cflags --libs sdl3)
    read -r -a sdl <<< "$flags"
    "$cc" -O2 -Dmain=Make_Menu_Font -Dfopen=ps3make_fopen -c port/tools/make_menu_font.c -o "$out/$name.o"
    "$cc" -std=gnu11 -O2 -DPORT_PKG -c port/src/plat_fprint.c -o "$out/$name.fp.o"
    "$cxx" -std=c++17 -O2 -pthread -static-libstdc++ -static-libgcc "$@" -I"$out" -I"$imgui" \
        port/setup/ps3make.cpp port/setup/ps3pkg.cpp port/setup/ps3make_ui.cpp \
        "$imgui"/{imgui,imgui_draw,imgui_tables,imgui_widgets,imgui_impl_sdl3,imgui_impl_sdlrenderer3}.cpp \
        "$out/$name.o" "$out/$name.fp.o" "${sdl[@]}" -o "$out/$name"
}

build gcc g++ bt3-make-pkg /opt/sdl3-linux
echo '1 ICON "port/setup/ps3make.ico"' | x86_64-w64-mingw32-windres -o "$out/icon.o"
build x86_64-w64-mingw32-gcc x86_64-w64-mingw32-g++ bt3-make-pkg.exe /opt/sdl3-win -static -municode -mwindows "$out/icon.o"
