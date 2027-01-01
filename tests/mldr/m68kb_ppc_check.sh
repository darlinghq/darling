#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The guest wrapper (LaunchCFMApp/cfm_m68k_stub.c) as a PowerPC object: it must compile with -Werror for the guest's 32-bit
# big-endian ABI (its static asserts on the handle and the register block's offsets hold there), and the symbols it leaves undefined
# must be exactly ten of the eleven flat calls of m68k_bridge_flat.h (m68kb_clock_sync is not called by the wrapper) and the libc names it is meant to use, and
# nothing else. The libc headers are tests/mldr/ppc_check/*.h, hand-written declarations of what the file uses, NOT the SDK's (the
# sysroot stage of tools/ppc-toolchain needs the libc and xnu submodules, which are not checked out): so this shows that the wrapper
# compiles for the guest's ABI and what it imports, not that it links on the private libSystem (time, localtime_r and sysconf are
# not in its export list, libSystem.tbd). Env: PPC_PREFIX (the toolchain of tests/mldr/macos/ppcguest), OUT (default: the current folder).
# Exit 77, and a line that says so by name, when the compiler is missing: it is skipped, not passed.
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
PPC_PREFIX=${PPC_PREFIX:-$ROOT/build-macos/toolchain/prefix}
OUT=${OUT:-$PWD}
GCC=$PPC_PREFIX/bin/powerpc-apple-darwin8-gcc
NM=$PPC_PREFIX/bin/powerpc-apple-darwin8-nm
if [ ! -x "$GCC" ] || [ ! -x "$NM" ]; then
	echo "SKIPPED: m68kb_ppc_check, no PowerPC compiler at $PPC_PREFIX (set PPC_PREFIX)"
	exit 77
fi
L=$ROOT/src/frameworks/Carbon/LaunchCFMApp
M=$ROOT/src/startup/mldr/emu/m68k
"$GCC" -std=gnu11 -ffreestanding -O2 -Wall -Wextra -Werror -DCFM_M68K_REGION_ALIGN=0x4000u \
	-I"$HERE/ppc_check" -I"$L" -I"$M" -I"$M/macos" -I"$ROOT/src/frameworks/Carbon/Classic" \
	-c "$L/cfm_m68k_stub.c" -o "$OUT/cfm_m68k_stub_ppc.o" || { echo "FAIL: cfm_m68k_stub.c does not compile for PowerPC"; exit 1; }
# saveGPR and restGPRx are the compiler's own out-of-line register saves (libgcc)
want="_fprintf _getenv _localtime_r ___stderrp _m68kb_create _m68kb_destroy _m68kb_fault_address _m68kb_run _m68kb_set_address_bits _m68kb_set_stub _m68kb_set_time_zone _m68kb_trace_enabled _m68kb_trace_set_lowmem_map _m68kb_trace_set_traps _strtoul _time restGPRx saveGPR"
got=$("$NM" -u "$OUT/cfm_m68k_stub_ppc.o" | tr -d ' ' | sort | tr '\n' ' ')
expected=$(printf '%s\n' $want | sort | tr '\n' ' ')
if [ "$got" != "$expected" ]; then
	echo "FAIL: the undefined symbols of the PowerPC object are not the expected ones"
	echo "  got:      $got"
	echo "  expected: $expected"
	exit 1
fi
echo "PASS m68kb_ppc_check"
