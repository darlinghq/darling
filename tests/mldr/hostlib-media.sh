#!/usr/bin/env bash
# Copyright (C) 2026 Lubos Dolezel.
# Compare the checked-in descriptions with this distribution's development headers.
set -euo pipefail

root=$(cd -- "$(dirname -- "$0")/../.." && pwd)
emu="$root/src/startup/mldr/emu"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cc=${CC:-cc}
read -r -a cflags <<< "$(pkg-config --cflags libavcodec libavformat libavutil libjpeg)"

cat > "$tmp/provider.c" <<'C'
void avcodec_version(void) {}
void jpeg_CreateDecompress(void) {}
C

providers=()
for soname in libavcodec.so.{60,61,62,63} libjpeg.so.{8,62} libavcodec.so.64; do
    # Deliberately give the files unrelated names. Only ELF describes the ABI.
    path="$tmp/provider-${#providers[@]}.so"
    "$cc" -shared -fPIC "-Wl,-soname,$soname" "$tmp/provider.c" -o "$path"
    providers+=("$path")
done

"$cc" "${cflags[@]}" -I"$emu/.." \
    "$root/tests/mldr/hostlib-media.c" "$emu/emu_hostlib.c" "$emu/emu_hostlib_x11.c" \
    "$emu"/hostlib/gen/*.c -ldl -o "$tmp/hostlib-media"
"$tmp/hostlib-media" "${providers[@]}"
