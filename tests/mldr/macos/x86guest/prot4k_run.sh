#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Tests 4K memory protection inside 16K host pages on x86_64 and i386 under FEX on arm64 macOS.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/prot4k}"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
MLDR="${MLDR_DIR:-$REPO/src/startup/mldr/macos}"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
LIBSYS_DIR="$MLDR/libsystem"
LD64="${LD64:-$REPO/build-macos/toolchain/prefix/bin/powerpc-apple-darwin8-ld}"
[ -x "$LD64" ] || LD64="$HOME/src/darling/build-macos/toolchain/prefix/bin/powerpc-apple-darwin8-ld"
[ -x "$LD64" ] || { echo "FAIL: cctools-port ld64 not found (set LD64)"; exit 2; }
export LD64
mkdir -p "$OUT/host" "$OUT/lib64/tbd" "$OUT/lib32" "$OUT/g"

env BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$OUT/host" MLDR_DIR="$MLDR" JOBS="${JOBS:-4}" "$FEX_DIR/run.sh" >"$OUT/host.log" 2>&1 || { tail -30 "$OUT/host.log"; exit 1; }
HOST="$OUT/host/fex_host"
"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$OUT/lib64" x86_64 >"$OUT/lib64/build.log" 2>&1 || { cat "$OUT/lib64/build.log"; exit 1; }
"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$OUT/lib32" i386 >"$OUT/lib32/build.log" 2>&1 || { cat "$OUT/lib32/build.log"; exit 1; }
cp "$LIBSYS_DIR/libSystem_x86_64.tbd" "$OUT/lib64/tbd/libSystem.tbd"

clang -arch x86_64 -O2 -fno-stack-protector -ffreestanding -fno-builtin -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load \
	-L"$OUT/lib64/tbd" -lSystem "$HERE/prot4k.c" -o "$OUT/g/prot4k_64"
clang -target i386-apple-macos10.6 -O2 -ffreestanding -fno-builtin -fno-stack-protector -c "$HERE/prot4k.c" -o "$OUT/g/prot4k_32.o"
"$LD64" -arch i386 -macosx_version_min 10.6 -e _main -bind_at_load -o "$OUT/g/prot4k_32" "$OUT/g/prot4k_32.o" "$OUT/lib32/libSystem.B.dylib"
codesign -s - -f "$OUT/g/prot4k_64" "$OUT/g/prot4k_32" 2>/dev/null

run_case() {
	local arch="$1" lib="$2" img="$3" mode="$4" rc=0
	perl -e 'alarm 20; exec @ARGV' "$HOST" --mode "$arch" --libsystem "$lib" "$img" "$mode" >"$OUT/o.out" 2>"$OUT/o.err" || rc=$?
	echo "$rc"
}

check_arch() {
	local arch="$1" lib="$2" img="$3"; shift 3
	local rc
	rc="$(run_case "$arch" "$lib" "$img" pos)"
	[ "$rc" = 0 ] && [ "$(cat "$OUT/o.out")" = "ABCD" ] || { echo "FAIL $arch pos: rc=$rc out='$(cat "$OUT/o.out")' $(tail -4 "$OUT/o.err")"; exit 4; }
	grep -q "rosetta_translated=0" "$OUT/o.err" || { echo "FAIL $arch: rosetta_translated != 0"; exit 4; }
	for m in "$@"; do
		rc="$(run_case "$arch" "$lib" "$img" "$m")"
		[ "$rc" = 70 ] && grep -q "guest memory fault:" "$OUT/o.err" && grep -q "pc in JIT code buffer: 1" "$OUT/o.err" || {
			echo "FAIL $arch $m: rc=$rc (want 70 fault in JIT) $(tail -3 "$OUT/o.err")"; exit 4
		}
	done
}

echo "== prot4k x86_64"
check_arch x86_64 "$OUT/lib64/libSystem.B.dylib" "$OUT/g/prot4k_64" none_store none_load none_lock none_simd ro_store ro_lock straddle_none unmapped_4k
echo "  ok: x86_64 positive (incl. mixed RW/NONE/RO/RX, straddle, write, lock) + 8 negatives"

echo "== prot4k i386"
check_arch i386 "$OUT/lib32/libSystem.B.dylib" "$OUT/g/prot4k_32" none_store none_load none_lock ro_store ro_lock straddle_none unmapped_4k
echo "  ok: i386 positive + 7 negatives"

echo "== mutation probes"
M1="$OUT/mut_nostrict"; mkdir -p "$M1"
sed 's/if (gmem_set_strict(1) < 0)/if (0)/' "$FEX_DIR/fex_host.cpp" >"$M1/fex_host.cpp"
! cmp -s "$M1/fex_host.cpp" "$FEX_DIR/fex_host.cpp" || { echo "FAIL: mut1 no-op"; exit 6; }
cp "$FEX_DIR/fex_mem_emu.h" "$M1/fex_mem_emu.h"
env BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$M1" FEX_HOST_SRC="$M1/fex_host.cpp" MLDR_DIR="$MLDR" "$FEX_DIR/run.sh" >"$M1/build.log" 2>&1
rc=0; perl -e 'alarm 20; exec @ARGV' "$M1/fex_host" --mode x86_64 --libsystem "$OUT/lib64/libSystem.B.dylib" "$OUT/g/prot4k_64" none_store >/dev/null 2>&1 || rc=$?
[ "$rc" = 41 ] || { echo "FAIL: mut_nostrict gave rc=$rc (want 41 bypass)"; exit 6; }
echo "  ok: drop gmem_set_strict(1) mutation lets none_store escape (rc=$rc)"

M2="$OUT/mut_deny"; mkdir -p "$M2"
cp "$FEX_DIR/fex_host.cpp" "$M2/fex_host.cpp"
sed 's/return EmuResult::kEmulated;/return EmuResult::kDenied;/g' "$FEX_DIR/fex_mem_emu.h" >"$M2/fex_mem_emu.h"
! cmp -s "$M2/fex_mem_emu.h" "$FEX_DIR/fex_mem_emu.h" || { echo "FAIL: mut2 no-op"; exit 6; }
env BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$M2" FEX_HOST_SRC="$M2/fex_host.cpp" MLDR_DIR="$MLDR" "$FEX_DIR/run.sh" >"$M2/build.log" 2>&1
rc=0; perl -e 'alarm 20; exec @ARGV' "$M2/fex_host" --mode x86_64 --libsystem "$OUT/lib64/libSystem.B.dylib" "$OUT/g/prot4k_64" pos >/dev/null 2>&1 || rc=$?
[ "$rc" != 0 ] || { echo "FAIL: mut_deny did not break pos"; exit 6; }
echo "  ok: deny emulation mutation breaks pos (rc=$rc)"

echo "prot4k OK"
