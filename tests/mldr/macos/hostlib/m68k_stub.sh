#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The guest stub of the m68k_bridge table, as one command: m68k_stub.sh OUTDIR writes OUTDIR/libm68k_bridge.dylib (ppc, install name
# /usr/lib/libm68k_bridge.dylib) and prints its path. It exports the eleven functions, each trapping from library 1's first
# number 0x44421000, and ___dh_abi_hash, which the host compares with its own table's (gen/m68k_bridge.c). It needs no header.
# Env: LD64 (the cctools-port ld64, as in stub_check.sh; its sibling -as and -nm are used).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
MH="$REPO/src/startup/mldr/macos/hostlib"
OUT="${1:?usage: m68k_stub.sh OUTDIR}"
LD64="${LD64:-$REPO/build-macos/toolchain/prefix/bin/powerpc-apple-darwin8-ld}"
[ -x "$LD64" ] || { echo "FAIL: no cctools-port ld64 at $LD64 (run tests/mldr/macos/probes/toolchain/run.sh or set LD64)" >&2; exit 2; }
T="${LD64%-ld}"
if [ -n "${M68K_BRIDGE_INC:-}" ]; then # the stub needs none of classic's files, but nothing of ours belongs in their folder
	python3 -I "$HERE/outdir_guard.py" "$OUT" "$M68K_BRIDGE_INC" "$M68K_BRIDGE_INC/.." || { echo "FAIL: OUTDIR $OUT is inside classic's sources ($M68K_BRIDGE_INC)" >&2; exit 2; }
fi
mkdir -p "$OUT"
clang -Wall -Werror -DHL_LIB=m68k_bridge -DHL_LIB_INDEX=HL_LIB_M68K_BRIDGE "$MH/hl_dump.c" "$REPO/src/startup/mldr/emu/hostlib/gen/m68k_bridge.c" -o "$OUT/hl_dump_m68k_bridge"
"$OUT/hl_dump_m68k_bridge" > "$OUT/m68k_bridge.dump"
grep -q '^base 0x44421000$' "$OUT/m68k_bridge.dump" || { echo "FAIL: m68k_bridge does not start at 0x44421000" >&2; exit 4; }
python3 -I "$MH/hostlib-stubgen.py" ppc "$OUT/m68k_bridge.dump" > "$OUT/m68k_bridge_stub.s"
"$T-as" -arch ppc -o "$OUT/m68k_bridge_stub.o" "$OUT/m68k_bridge_stub.s"
"$LD64" -arch ppc -dylib -macosx_version_min 10.5 -install_name /usr/lib/libm68k_bridge.dylib -o "$OUT/libm68k_bridge.dylib" "$OUT/m68k_bridge_stub.o"
lc="$(otool -l "$OUT/libm68k_bridge.dylib")"
printf '%s\n' "$lc" | grep -q 'cmd LC_DYLD_INFO' && { echo "FAIL: 10.5 stub unexpectedly contains LC_DYLD_INFO" >&2; exit 4; }
printf '%s\n' "$lc" | grep -q 'version 10.5$' || { echo "FAIL: stub is not LC_VERSION_MIN_MACOSX 10.5" >&2; exit 4; }
echo "$OUT/libm68k_bridge.dylib"
