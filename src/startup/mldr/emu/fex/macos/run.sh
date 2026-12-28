#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# build FEXCore (Zagrios/FEX Darwin fork, pinned) for macOS arm64 and run hand-assembled x86_64 guests
# through it with fex_host. No Rosetta, no Linux, no system install.
# Env: OUT (default build-macos/fex), JOBS (default 4).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/fex}"
JOBS="${JOBS:-4}"
PIN=ea5cd565957966dd12e8404cd955861b459e332f # keep in sync with fetch.sh
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
for t in cmake ninja python3 git c++ perl; do command -v "$t" >/dev/null || { echo "FAIL: $t not found"; exit 2; }; done
mkdir -p "$OUT"

SRC="$OUT/fex-src"
STAMP="$PIN $(shasum -a 256 "$HERE/fetch.sh" | cut -d' ' -f1)"
if [ ! -f "$SRC/.fetched" ]; then
	# a dir without the stamp is a failed or foreign clone: never reuse it, never delete it
	[ ! -e "$SRC" ] || { echo "FAIL: $SRC exists without a fetch stamp; move it away"; exit 1; }
	"$HERE/fetch.sh" "$SRC" "$STAMP"
fi
[ "$(cat "$SRC/.fetched")" = "$STAMP" ] || { echo "FAIL: $SRC was fetched with another pin or fetch.sh; move it away"; exit 1; }
[ "$(git -C "$SRC" rev-parse HEAD)" = "$PIN" ] || { echo "FAIL: $SRC is not at $PIN; move it away"; exit 1; }

B="$OUT/build"
cmake -S "$SRC" -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release -DENABLE_LTO=OFF -DENABLE_CCACHE=OFF \
	-DENABLE_FEX_ALLOCATOR=OFF -DENABLE_OFFLINE_TELEMETRY=OFF -DBUILD_FEXCONFIG=OFF -DBUILD_TESTING=OFF \
	-DCMAKE_DISABLE_FIND_PACKAGE_xxhash=ON -DCMAKE_DISABLE_FIND_PACKAGE_fmt=ON -DCMAKE_DISABLE_FIND_PACKAGE_range-v3=ON \
	-DCMAKE_DISABLE_FIND_PACKAGE_unordered_dense=ON -DCMAKE_IGNORE_PREFIX_PATH=/opt/homebrew \
	>"$OUT/cmake.log" 2>&1 || { tail -30 "$OUT/cmake.log"; exit 1; }
ninja -C "$B" -j"$JOBS" >"$OUT/ninja.log" 2>&1 || { tail -40 "$OUT/ninja.log"; exit 1; }
file "$B/FEXCore/Source/libFEXCore.a" | grep -q 'ar archive' || { echo "FAIL: no libFEXCore.a"; exit 1; }

# The harness is compiled with the exact flags ninja used for a FEXCore source (struct layouts depend on the defines).
FLAGS="$(ninja -C "$B" -t commands FEXCore | grep 'Interface/Core/Core.cpp$' | sed -e 's|^[^ ]* ||' -e 's| -MD .*||' || true)"
[ -n "$FLAGS" ] || { echo "FAIL: cannot read FEXCore compile flags"; exit 1; }
LIBS="$(find "$B" -name '*.a' ! -name 'libJemallocLibs.a' | sort | tr '\n' ' ')"
HOST="$OUT/fex_host"
# FLAGS holds quoted defines (-DINLINE="static inline") as cmake wrote them for ninja: it needs eval
# shellcheck disable=SC2086
eval c++ "$FLAGS" -Wno-unused-parameter -fno-color-diagnostics -o '"$HOST"' '"$HERE/fex_host.cpp"' $LIBS 2>"$OUT/host-build.log" || { cat "$OUT/host-build.log"; exit 1; }
codesign -s - -f "$HOST"
file "$HOST" | grep -q arm64 || { echo "FAIL: host is not arm64"; exit 1; }

G="$OUT/guests"; mkdir -p "$G"
for m in hello hello_mut exit3 badfd mprotect4k badsys linuxsys ud2 badop fault_far fault_hole write_far write_huge write_hole loop write_fd3 exit256 exit70; do
	python3 -I "$HERE/mkguest.py" "$G/$m.bin" --mode "$m"
done

fail=0
check() { echo "FAIL: $*"; fail=1; }
# stdout in $G/out (exact bytes), stderr in $G/err; the harness has its own alarm, perl's is the backstop
run() { rc=0; perl -e 'alarm 20; exec @ARGV' "$HOST" "$G/$1.bin" >"$G/out" 2>"$G/err" || rc=$?; out="$(cat "$G/out")"; }

run hello
printf 'hello x86_64\n' | cmp -s - "$G/out" || check "hello: stdout was '$out' (want exactly 'hello x86_64' and a newline)"
[ "$rc" = 0 ] || check "hello: exit $rc"
grep -q "host arch=arm64 rosetta_translated=0" "$G/err" || check "hello: not native arm64"
grep -q "^fex_host: translated_blocks=2 guest_syscalls=2$" "$G/err" || check "hello: counters: $(tail -1 "$G/err")"
run hello_mut
{ [ "$out" = "hullo x86_64" ] && [ "$rc" = 0 ]; } || check "hello_mut: '$out' rc=$rc (output must follow the guest bytes)"
run exit3;  [ "$rc" = 3 ]  || check "exit3: status $rc"
run badfd;  [ "$rc" = 9 ]  || check "badfd: status $rc, want EBADF (9)"
# fd 3 is open on the host: the harness serves only fds 1 and 2, so the guest must get EBADF and the file stays empty
rc=0; perl -e 'alarm 20; exec @ARGV' "$HOST" "$G/write_fd3.bin" >/dev/null 2>"$G/err" 3>"$G/fd3" || rc=$?
{ [ "$rc" = 9 ] && [ ! -s "$G/fd3" ]; } || check "write_fd3: rc=$rc, fd3 size $(wc -c <"$G/fd3")"
run write_hole; [ "$rc" = 14 ] || check "write_hole: status $rc, want EFAULT (14)"
# the host refuses 16K-unaligned protection changes: this shows only that host mprotect returns EINVAL
run mprotect4k
{ [ "$rc" = 22 ] && grep -q "host mprotect(guest 0x11000, 0x1000) failed: Invalid argument" "$G/err"; } || check "mprotect4k: rc=$rc $(cat "$G/err")"
for pair in badsys:"unsupported guest syscall 0x2000fff" linuxsys:"unsupported guest syscall 0x1 " \
	ud2:"guest exception: trap 6 signal 4" badop:"FEXCore: Invalid instruction in entry block" \
	fault_far:"guest 0x700000000000 (outside the guest window), pc in JIT code buffer: 1" \
	fault_hole:"guest 0x300000 (inside the guest window), pc in JIT code buffer: 1" \
	write_far:"guest address range 0x700000000000+0xd is outside the guest window" \
	write_huge:"guest address range 0x10100+0xfffffffffffff000 is outside the guest window" \
	loop:"guest ran too long" \
	exit256:"guest exit status 256 is out of range or reserved" exit70:"guest exit status 70 is out of range or reserved"; do
	m="${pair%%:*}"; want="${pair#*:}"
	t0=$SECONDS
	run "$m"
	[ "$m" != loop ] || [ $((SECONDS - t0)) -lt 15 ] || check "loop took $((SECONDS - t0)) s: the harness alarm (10 s) did not fire before the 20 s backstop"
	{ [ "$rc" = 70 ] && [ -z "$out" ] && grep -q "^fex_host: .*$want" "$G/err"; } || check "$m: rc=$rc $(tail -2 "$G/err")"
done
run ud2; ! grep -q "Invalid instruction" "$G/err" || check "ud2 printed the invalid-opcode message of badop"
if [ "$fail" = 0 ]; then echo "ALL PASS"; else echo "SOME FAILED"; exit 1; fi
