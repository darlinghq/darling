#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Compiles libsystem_cxx_headers.cpp against our libc headers and fails if a C function gets a C++ name or is not exported.
# Usage: libsystem_cxx_headers.sh   (no build needed; takes a second)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
LS="$(cd "$HERE/../../../src/startup/mldr/macos/libsystem" && pwd)"
TM="$(mktemp -d)"
trap 'rm -rf "$TM"' EXIT
GUEST_ARCH=(-arch arm64) # arch-lint: guest
RES="$(clang -print-resource-dir)/include"

# undefined INCLUDE_DIR: the object's undefined symbols, one per line
undefined() {
	clang++ "${GUEST_ARCH[@]}" -std=gnu++14 -Wall -Werror -nostdinc -nostdinc++ -isystem "$1" -isystem "$RES" -c "$HERE/libsystem_cxx_headers.cpp" -o "$TM/t.o"
	nm -u "$TM/t.o" | sed 's/^[[:space:]]*//' | sort -u
}
undefined "$LS/libc/include" > "$TM/undef"
[ "$(wc -l < "$TM/undef")" -eq 16 ] || { echo "FAIL: expected 16 functions, got:"; cat "$TM/undef"; exit 1; }
if grep '^__Z' "$TM/undef"; then echo "FAIL: the functions above have C++ names"; exit 1; fi
python3 "$LS/tbd_symbols.py" "$LS/libSystem.tbd" | sort -u > "$TM/exports"
missing="$(comm -23 "$TM/undef" "$TM/exports")"
[ -z "$missing" ] || { echo "FAIL: not exported: $missing"; exit 1; }
echo "ok: 16 functions keep their C names and are exported"

# Mutation: without its guard, strings.h must fail the check
cp -R "$LS/libc/include" "$TM/include"
printf '#include <string.h>\nint fls(int);\n' > "$TM/include/strings.h"
undefined "$TM/include" | grep -q '^__Z' || { echo "FAIL: an unguarded fls was not noticed"; exit 1; }
echo "ok: an unguarded declaration is noticed"
echo "libsystem_cxx_headers OK"
