#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# build Darling's PPC engine (darling-dolphin-ppc, patched for Darwin) for macOS arm64, craft
# PPC Mach-O guests with mkguest.py, run them through ppc_host and check the results.
# Env: OUT (default build-macos/ppc), DOLPHIN_PPC_SRC (reuse a local clone; it is copied, never modified),
#      CORES (default "interpreter cached jit"), JOBS (ninja -j, default 4), BUILD_ONLY=1 (stop after building), PPC_EXTRA_TARGETS (more ninja targets,
#      e.g. ppcg_host; PPCG_HOST_SRC and PPCG_MLDR_DIR redirect its sources).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/ppc}"
CORES="${CORES:-interpreter cached jit}"
PIN=2abecd8f1c760292f37faed921a5844cd79efb1f
. "$HERE/../../../macos/host/host_arch.sh"
require_host_arch arm64 "the ppc engine build and harness are arm64-host only until Jit64 is wired"
. "$HERE/../../../macos/libsystem/libc/shared_cache.sh"
refuse_shared "$OUT"
mkdir -p "$OUT"

SRC="$OUT/dolphin-ppc"
STAMP="$PIN $(shasum -a 256 "$HERE/dolphin-ppc-darwin.patch" | cut -d" " -f1)"
if [ ! -f "$SRC/.darwin-patched" ]; then
	# a dir without the stamp is a failed or foreign clone: never reuse it, never delete it
	[ ! -e "$SRC" ] && [ ! -e "$SRC.partial" ] || { echo "FAIL: $SRC or $SRC.partial exists without a patch stamp; move it away"; exit 1; }
	if [ -n "${DOLPHIN_PPC_SRC:-}" ]; then
		git clone -q --no-hardlinks "$DOLPHIN_PPC_SRC" "$SRC.partial"
	else
		git clone -q https://github.com/darlinghq/darling-dolphin-ppc.git "$SRC.partial"
	fi
	git -C "$SRC.partial" checkout -q "$PIN"
	git -C "$SRC.partial" apply "$HERE/dolphin-ppc-darwin.patch"
	echo "$STAMP" >"$SRC.partial/.darwin-patched"
	mv "$SRC.partial" "$SRC"
fi
[ "$(cat "$SRC/.darwin-patched")" = "$STAMP" ] || { echo "FAIL: $SRC was patched with another pin or patch; move it away"; exit 1; }
cmake -S "$HERE" -B "$OUT/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DDOLPHIN_PPC_DIR="$SRC" \
	-DDARLING_SRC="$REPO/src" -DCMAKE_PREFIX_PATH=/opt/homebrew -DPPCG_HOST_SRC="${PPCG_HOST_SRC:-$HERE/../../../../../../tests/mldr/macos/ppcguest/ppcg_host.c}" -DPPCG_MLDR_DIR="${PPCG_MLDR_DIR:-$HERE/../../../macos}" >"$OUT/cmake.log" 2>&1 || { cat "$OUT/cmake.log"; exit 1; }
ninja -C "$OUT/build" -j"${JOBS:-4}" ppc_host ${PPC_EXTRA_TARGETS:-} >"$OUT/ninja.log" 2>&1 || { tail -30 "$OUT/ninja.log"; exit 1; }
if [ "${DARLING_DEBUG_BUILD:-0}" != 1 ] && [ -f "$OUT/build/compile_commands.json" ] && grep -Eq '(^|[[:space:]"])-O0([[:space:]"]|$)' "$OUT/build/compile_commands.json"; then
	echo "FAIL: -O0 found in $OUT/build/compile_commands.json (set DARLING_DEBUG_BUILD=1 only for intentional debug builds)" >&2; exit 1
fi
HOST="$OUT/build/ppc_host"
codesign -s - -f "$HOST"
for t in ${PPC_EXTRA_TARGETS:-}; do codesign -s - -f "$OUT/build/$t"; done
file "$HOST" | grep -q arm64 || { echo "FAIL: host is not arm64"; exit 1; }
[ -z "${BUILD_ONLY:-}" ] || exit 0 # tests/mldr/macos/ppcguest/run.sh wants only the engine and its harness binaries

G="$OUT/guests"; mkdir -p "$G"
for m in hello badsys illegal fault badfd exit3 machself; do python3 -I "$HERE/mkguest.py" "$G/$m.ppc" --mode "$m"; done
file "$G/hello.ppc" | grep -q "Mach-O executable ppc" || { echo "FAIL: file does not accept the guest"; exit 1; }
otool -h "$G/hello.ppc" | grep -q " 18 " || { echo "FAIL: otool header cputype"; exit 1; }
echo "guest: $(file -b "$G/hello.ppc")"

fail=0
check() { echo "FAIL: $*"; fail=1; }
for core in $CORES; do
	echo "===== core $core"
	export DARLING_PPC_CORE="$core" DARWIN_PPC_INTERPRETED_HITS=0
	rc=0; out="$("$HOST" "$G/hello.ppc" 2>"$G/err")" || rc=$?
	[ "$out" = "hello ppc" ] || check "$core hello: stdout was '$out'"
	[ "$rc" = 0 ] || check "$core hello: exit $rc"
	grep -q "arch=arm64 rosetta_translated=0" "$G/err" || check "$core: not native arm64"
	if [ "$core" != interpreter ]; then # the core must really have translated blocks
		blocks="$(sed -n 's/^ppc_host: translated_blocks=//p' "$G/err")"
		[ "${blocks:-0}" -gt 0 ] 2>/dev/null && echo "$core: translated_blocks=$blocks" || check "$core: translated_blocks=${blocks:-none}"
	fi
	! grep -q "failed to start" "$G/err" || check "$core: the engine fell back to the interpreter"
	rc=0; "$HOST" "$G/machself.ppc" >/dev/null 2>"$G/err" || rc=$? # the guest's Mach trap reaches the host task port
	{ [ "$rc" = 0 ] && grep -Eq "mach trap -28 -> 0x[0-9a-f]*[1-9a-f]" "$G/err"; } || check "$core machself: rc=$rc $(tail -1 "$G/err")"
	rc=0; "$HOST" "$G/exit3.ppc" >/dev/null 2>&1 || rc=$?
	[ "$rc" = 3 ] || check "$core exit3: status $rc, want 3"
	# negative: unknown syscall number and illegal instruction must die loudly
	rc=0; "$HOST" "$G/badsys.ppc" >/dev/null 2>"$G/err" || rc=$?
	{ [ "$rc" = 70 ] && grep -q "unsupported guest syscall 32767" "$G/err"; } || check "$core badsys: rc=$rc $(cat "$G/err")"
	rc=0; "$HOST" "$G/illegal.ppc" >/dev/null 2>"$G/err" || rc=$?
	{ [ "$rc" = 70 ] && grep -q "guest exception 1 (cause 0x80000) at pc 0x00004200" "$G/err"; } || check "$core illegal: rc=$rc $(cat "$G/err")"
	rc=0; "$HOST" "$G/badfd.ppc" >/dev/null 2>&1 || rc=$?
	[ "$rc" = 9 ] || check "$core badfd: status $rc, want EBADF (9)"
	rc=0; DARWIN_PPC_INTERPRETED_HITS=x "$HOST" "$G/hello.ppc" >/dev/null 2>"$G/err" || rc=$?
	{ [ "$rc" = 70 ] && grep -q 'INTERPRETED_HITS="x" is not a valid hit count' "$G/err"; } || check "$core bad hits value: rc=$rc"
	rc=0; "$HOST" "$G/fault.ppc" >/dev/null 2>"$G/err" || rc=$?
	{ [ "$rc" = 70 ] && grep -q "guest exception 3 .*address 0x00100000" "$G/err"; } || check "$core fault: rc=$rc $(cat "$G/err")"
	# negative: corrupt images (magic, cputype, truncation, unaligned segment)
	python3 -I - "$G" <<'EOF'
import sys, struct
g = sys.argv[1]
d = open(g + "/hello.ppc", "rb").read()
open(g + "/bad_magic.ppc", "wb").write(b"\xca\xfe\xba\xbe" + d[4:])
open(g + "/bad_cpu.ppc", "wb").write(d[:4] + struct.pack(">I", 7) + d[8:])
open(g + "/trunc.ppc", "wb").write(d[:200])
open(g + "/bad_seg.ppc", "wb").write(d[:28 + 24] + struct.pack(">I", 0x4100) + d[28 + 28:])
EOF
	for pair in bad_magic:"not a 32-bit big-endian" bad_cpu:"is not PowerPC" trunc:"load commands exceed" bad_seg:"segment at 0x4100: .*not aligned to the host page"; do
		bad="${pair%%:*}"; want="${pair#*:}"
		rc=0; "$HOST" "$G/$bad.ppc" >/dev/null 2>"$G/err" || rc=$?
		{ [ "$rc" = 70 ] && grep -q "^ppc_host: .*$want" "$G/err"; } || check "$core $bad: rc=$rc $(tail -1 "$G/err")"
	done
done
unset DARLING_PPC_CORE DARWIN_PPC_INTERPRETED_HITS
if [ "$fail" = 0 ]; then echo "ALL PASS ($CORES)"; else echo "SOME FAILED"; exit 1; fi
