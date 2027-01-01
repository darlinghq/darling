#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# A ppcg_host that opens classic's m68k provider through the m68k_bridge table, as one command: m68k_host.sh OUTDIR writes
# OUTDIR/ppcg_host and prints its path. The host has the m68k_bridge table only (no test library); a host built without
# -DHL_BRIDGE_M68K has no bridge code at all. Classic's sources are only read, never copied.
# Env (all read only):
#   M68K_BRIDGE_INC      the folder with m68k_bridge.h and m68k_bridge_flat.h (emu/m68k/macos; the engine's headers are one folder up)
#   M68K_PROVIDER_OBJS   classic's own objects and libraries that define m68kb_open, m68kb_close and the eleven functions (and the engine
#                        behind them), space separated; they are linked as they are
#                        Its flat functions are found by name with dlsym in the host executable: give them as objects, not as a member of a static
#                        archive nothing else pulls in (the linker would drop them), and not as a dylib (the lookup is in the executable only).
#                        Either way the open ends loudly, never with a quiet wrong call.
#   PPC_LIBS             a folder with libdolphin-ppc.a and darwin_ppc.cpp.o; FMT_DIR: the folder of libfmt.dylib (default brew's)
# The stub the guest links against comes from m68k_stub.sh, built from the same branch as this host.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="${SRC_ROOT:-$(cd "$HERE/../../../.." && pwd)}"
. "$ROOT/src/startup/mldr/macos/host/host_arch.sh"
MH="$ROOT/src/startup/mldr/macos"
OUT="${1:?usage: m68k_host.sh OUTDIR}"
M68K_INC="${M68K_BRIDGE_INC:?M68K_BRIDGE_INC names the folder with m68k_bridge.h}"
for h in m68k_bridge.h m68k_bridge_flat.h; do [ -f "$M68K_INC/$h" ] || { echo "FAIL: no $h in $M68K_INC" >&2; exit 2; }; done
# classic's sources are only read: a result written into their folder would be mistaken for theirs
python3 -I "$HERE/outdir_guard.py" "$OUT" "$M68K_INC" "$M68K_INC/.." || { echo "FAIL: OUTDIR $OUT is inside classic's sources ($M68K_INC)" >&2; exit 2; }
: "${M68K_PROVIDER_OBJS:?M68K_PROVIDER_OBJS names the classic provider objects}"
[ -f "${PPC_LIBS:-/nonexistent}/libdolphin-ppc.a" ] || { echo "FAIL: PPC_LIBS must name a directory with libdolphin-ppc.a and darwin_ppc.cpp.o" >&2; exit 2; }
require_host_arch arm64 "the ppc engine of ppcg_host runs on Apple silicon only"
FMT_DIR="${FMT_DIR:-$(brew --prefix fmt 2> /dev/null)/lib}"
M68K_FLAT_FLAGS=(-DM68K_FLAT_H -I"$M68K_INC")
. "$HERE/hostlib_leg_ppc.sh"
ppc_build_host "$OUT" "" "-DHL_BRIDGE_M68K" 1
echo "$OUT/ppcg_host"
