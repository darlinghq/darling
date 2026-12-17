#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# build FEXCore (Zagrios/FEX Darwin fork, pinned) for macOS arm64 and run hand-assembled x86_64 guests
# through it with fex_host. No Rosetta, no Linux, no system install.
# i386 and x86_64 Mach-O guests too (mapper and gmem in src/startup/mldr/macos).
# Env: OUT (default build-macos/fex), JOBS (default 4), BUILD_ONLY=1 (stop after building fex_host); probes.py sets HOST_OUT, FEX_HOST_SRC and MLDR_DIR (scratch copies).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../../.." && pwd)"
[ ! -x "$REPO/tests/mldr/macos/check_licence_hygiene.sh" ] || "$REPO/tests/mldr/macos/check_licence_hygiene.sh" --staged --repo "$REPO"
OUT="${OUT:-$REPO/build-macos/fex}"
HOST_OUT="${HOST_OUT:-$OUT}"
HOST_SRC="${FEX_HOST_SRC:-$HERE/fex_host.cpp}"
MLDR="${MLDR_DIR:-$HERE/../../../macos}"
JOBS="${JOBS:-4}"
PIN=ea5cd565957966dd12e8404cd955861b459e332f # keep in sync with fetch.sh
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
for t in cmake ninja python3 git c++ perl; do command -v "$t" >/dev/null || { echo "FAIL: $t not found"; exit 2; }; done
mkdir -p "$OUT" "$HOST_OUT"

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
cmake -S "$SRC" -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DENABLE_LTO=OFF -DENABLE_CCACHE=OFF \
	-DENABLE_FEX_ALLOCATOR=OFF -DENABLE_OFFLINE_TELEMETRY=OFF -DBUILD_FEXCONFIG=OFF -DBUILD_TESTING=OFF \
	-DCMAKE_DISABLE_FIND_PACKAGE_xxhash=ON -DCMAKE_DISABLE_FIND_PACKAGE_fmt=ON -DCMAKE_DISABLE_FIND_PACKAGE_range-v3=ON \
	-DCMAKE_DISABLE_FIND_PACKAGE_unordered_dense=ON -DCMAKE_IGNORE_PREFIX_PATH=/opt/homebrew \
	>"$OUT/cmake.log" 2>&1 || { tail -30 "$OUT/cmake.log"; exit 1; }
ninja -C "$B" -j"$JOBS" >"$OUT/ninja.log" 2>&1 || { tail -40 "$OUT/ninja.log"; exit 1; }
if [ "${DARLING_DEBUG_BUILD:-0}" != 1 ] && [ -f "$B/compile_commands.json" ] && grep -Eq '(^|[[:space:]"])-O0([[:space:]"]|$)' "$B/compile_commands.json"; then
	echo "FAIL: -O0 found in $B/compile_commands.json (set DARLING_DEBUG_BUILD=1 only for intentional debug builds)" >&2; exit 1
fi
file "$B/FEXCore/Source/libFEXCore.a" | grep -q 'ar archive' || { echo "FAIL: no libFEXCore.a"; exit 1; }

# The harness is compiled with the exact flags ninja used for a FEXCore source (struct layouts depend on the defines).
FLAGS="$(ninja -C "$B" -t commands FEXCore | grep 'Interface/Core/Core.cpp$' | sed -e 's|^[^ ]* ||' -e 's| -MD .*||' || true)"
[ -n "$FLAGS" ] || { echo "FAIL: cannot read FEXCore compile flags"; exit 1; }
LIBS="$(find "$B" -name '*.a' ! -name 'libJemallocLibs.a' ! -name 'libcephes_128bit.a' | sort | tr '\n' ' ')"
MSUN_SRC="$OUT/msun-src"
MSUN_PIN=c8918d6c7412fce87922e9bd7e4f5c7d7ca96eb7
MSUN_STAMP="$MSUN_PIN $(shasum -a 256 "$HERE/fetch_msun.sh" | cut -d' ' -f1)"
if [ ! -f "$MSUN_SRC/.fetched" ]; then
	[ ! -e "$MSUN_SRC" ] || { echo "FAIL: $MSUN_SRC exists without a fetch stamp; move it away"; exit 1; }
	"$HERE/fetch_msun.sh" "$MSUN_SRC" "$MSUN_STAMP"
fi
[ "$(cat "$MSUN_SRC/.fetched")" = "$MSUN_STAMP" ] || { echo "FAIL: $MSUN_SRC fetch stamp mismatch; move it away"; exit 1; }
[ "$(git -C "$MSUN_SRC" rev-parse HEAD)" = "$MSUN_PIN" ] || { echo "FAIL: $MSUN_SRC is not at $MSUN_PIN; move it away"; exit 1; }
MSUN_GEN="$OUT/msun-gen"
SF_INC="$SRC/External/SoftFloat-3e/include"
if [ ! -f "$MSUN_GEN/.stamp" ] || [ "$HERE/msun_prep.py" -nt "$MSUN_GEN/.stamp" ]; then
	python3 -I "$HERE/msun_prep.py" "$MSUN_SRC" "$MSUN_GEN"
	echo "$MSUN_STAMP" > "$MSUN_GEN/.stamp"
fi
MSUN_CF=(-arch arm64 -std=c++20 -O2 -Wall -Wno-missing-braces -Wno-unused-const-variable -Wno-parentheses -DSOFTFLOAT_BUILTIN_CLZ=1 -DSOFTFLOAT_FAST_INT64=1 -DFEXCORE_PRESERVE_ALL_ATTR= -I"$HERE" -I"$MSUN_GEN" -I"$SF_INC" -I"$SF_INC/SoftFloat-3e")
for sf in "$MSUN_GEN"/*.cpp; do
	so="${sf%.cpp}.o"
	if [ ! -f "$so" ] || [ "$sf" -nt "$so" ] || [ "$HERE/msun_f128.hpp" -nt "$so" ]; then clang++ "${MSUN_CF[@]}" -c "$sf" -o "$so"; fi
done
ar rcs "$OUT/libmsun_f128.a" "$MSUN_GEN"/*.o
clang++ "${MSUN_CF[@]}" -c "$HERE/msun_cephes_shim.cpp" -o "$OUT/msun_cephes_shim.o"
HOST="$HOST_OUT/fex_host"
# the mapper and gmem are freestanding C (raw syscalls); the harness links them as objects
for f in macho_map gmem binder; do
	clang -arch arm64 -O2 -Wall -Wextra -Werror -fno-builtin -fno-stack-protector -ffreestanding -I"$MLDR" -I"$REPO/src/startup/mldr" -c "$MLDR/$f.c" -o "$HOST_OUT/$f.o"
done
# FLAGS holds quoted defines (-DINLINE="static inline") as cmake wrote them for ninja: it needs eval
# shellcheck disable=SC2086
eval c++ "$FLAGS" -I'"$MLDR"' -Wno-unused-parameter -fno-color-diagnostics -o '"$HOST"' '"$HOST_SRC"' '"$HOST_OUT/macho_map.o"' '"$HOST_OUT/gmem.o"' '"$HOST_OUT/binder.o"' '"$OUT/msun_cephes_shim.o"' $LIBS '"$OUT/libmsun_f128.a"' '"$B/External/SoftFloat-3e/libsoftfloat_3e.a"' 2>"$HOST_OUT/host-build.log" || { cat "$HOST_OUT/host-build.log"; exit 1; }
if nm "$HOST" 2>/dev/null | grep -q 'cephes_f128_'; then echo "FAIL: $HOST must not link cephes_f128_" >&2; exit 1; fi
codesign -s - -f "$HOST"
file "$HOST" | grep -q arm64 || { echo "FAIL: host is not arm64"; exit 1; }
[ -z "${BUILD_ONLY:-}" ] || exit 0 # tests/mldr/macos/x86guest/run.sh wants only the harness

G="$HOST_OUT/guests"; mkdir -p "$G"
for m in hello hello_mut exit3 badfd mprotect4k badsys linuxsys ud2 badop fault_far fault_hole write_far write_huge write_hole loop write_fd3 exit256 exit70; do
	python3 -I "$HERE/mkguest.py" "$G/$m.bin" --mode "$m"
done

fail=0
check() { echo "FAIL: $*"; fail=1; }
# stdout in $G/out (exact bytes), stderr in $G/err; the harness has its own alarm, perl's is the backstop
run() { rc=0; perl -e 'alarm 20; exec @ARGV' "$HOST" ${MODE:+--mode "$MODE"} "$G/$1.bin" >"$G/out" 2>"$G/err" || rc=$?; out="$(cat "$G/out")"; }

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

# ---- i386 guests (thin Mach-O through the mapper and gmem), and x86_64 and fat Mach-O files ----
for m in hello hello_mut exit3 exit256 exit70 dec32 data lseek badfd lseek_badfd write_fd3 lseek_fd3 write_hole4k badsys sysenter ud2 loop fault_hole fault_peel fault_below fault_wrap_big \
	fault_wrap_sib push_wrap write_far write_huge write_hole stack_wild stack_hole; do
	python3 -I "$HERE/mkguest.py" "$G/i_$m.bin" --mode "$m" --format i386
done
python3 -I "$HERE/mkguest.py" "$G/x_hello.bin" --format x86_64
python3 -I "$HERE/mkguest.py" "$G/fat.bin" --format fat
MODE=i386
run i_hello
printf 'hello i386\n' | cmp -s - "$G/out" || check "i386 hello: stdout was '$out' (want exactly 'hello i386' and a newline)"
[ "$rc" = 0 ] || check "i386 hello: exit $rc"
grep -q "host arch=arm64 rosetta_translated=0" "$G/err" || check "i386 hello: not native arm64"
grep -q "^fex_host: guest mode=i386 image=mach-o$" "$G/err" || check "i386 hello: mode line: $(sed -n 2p "$G/err")"
grep -q "^fex_host: translated_blocks=2 guest_syscalls=2$" "$G/err" || check "i386 hello: counters: $(tail -1 "$G/err")"
run i_hello_mut
{ [ "$out" = "hullo i386" ] && [ "$rc" = 0 ]; } || check "i386 hello_mut: '$out' rc=$rc (output must follow the guest bytes)"
run i_exit3; [ "$rc" = 3 ] || check "i386 exit3: status $rc"
run i_badfd; [ "$rc" = 9 ] || check "i386 badfd: status $rc, want EBADF (9)"
run i_lseek_badfd; [ "$rc" = 9 ] || check "i386 lseek_badfd: status $rc, want EBADF (9)"
run i_dec32; [ "$rc" = 15 ] || check "i386 dec32: status $rc, want 15 (0x48 decodes as dec eax in 32-bit mode)"
run i_data; [ "$rc" = 65 ] || check "i386 data: status $rc, want 65 (store and load in the data segment)"
# lseek: a 64-bit argument pair in, edx:eax out. $G/out is a regular file, so the guest can seek in it (it exits 41, 42 or 43 otherwise).
run i_lseek
{ [ "$rc" = 0 ] && printf 'hello i386\n' | cmp -s - "$G/out"; } || check "i386 lseek: rc=$rc (41/42: 64-bit offset or result wrong, 43: CF set) out=$(wc -c <"$G/out") bytes"
run i_write_hole; { [ "$rc" = 14 ] && [ -z "$out" ]; } || check "i386 write_hole: rc=$rc out='$out', want EFAULT (14)"
run i_write_hole4k; { [ "$rc" = 14 ] && [ -z "$out" ]; } || check "i386 write_hole4k: rc=$rc out=$(wc -c <"$G/out") bytes, want EFAULT (14) and no output for the unmapped 4K page 0x3000 inside a populated host page"
# fd 3 is open on the host here: the harness serves only fds 1 and 2, so the guest gets EBADF and the file stays empty
for m in write_fd3 lseek_fd3; do
	rc=0; perl -e 'alarm 20; exec @ARGV' "$HOST" --mode i386 "$G/i_$m.bin" >/dev/null 2>"$G/err" 3>"$G/fd3" || rc=$?
	{ [ "$rc" = 9 ] && [ ! -s "$G/fd3" ]; } || check "i386 $m: rc=$rc, fd3 size $(wc -c <"$G/fd3"), want EBADF (9)"
done
run i_stack_hole; [ "$rc" = 14 ] || check "i386 stack_hole: status $rc, want EFAULT (14)"
for pair in exit256:"guest exit status 256 is out of range or reserved" exit70:"guest exit status 70 is out of range or reserved" \
	badsys:"unsupported guest syscall 0xfff at eip 0x" \
	sysenter:"guest exception: trap 6 signal 4" ud2:"guest exception: trap 6 signal 4" loop:"guest ran too long" \
	fault_hole:"guest 0x300000 (inside the guest window), pc in JIT code buffer: 1" \
	fault_peel:"guest 0x10000000f (outside the guest window), pc in JIT code buffer: 1" \
	fault_below:"guest 0xfffffffffffffff0 (outside the guest window), pc in JIT code buffer: 1" \
	fault_wrap_big:"guest 0x7fff (inside the guest window), pc in JIT code buffer: 1" \
	fault_wrap_sib:"guest 0x300000 (inside the guest window), pc in JIT code buffer: 1" \
	push_wrap:"guest 0xfffffffffffffffc (outside the guest window), pc in JIT code buffer: 1" \
	write_far:"guest address range 0xffffff00+0x200 is outside the guest window" \
	write_huge:"guest address range 0x1400+0xfffff000 is outside the guest window" \
	stack_wild:"guest address range 0x100000000+0x4 is outside the guest window"; do
	m="${pair%%:*}"; want="${pair#*:}"
	run "i_$m"
	{ [ "$rc" = 70 ] && [ -z "$out" ] && grep -q "^fex_host: .*$want" "$G/err"; } || check "i386 $m: rc=$rc $(tail -2 "$G/err")"
done
# Mach-O files: a flat image is x86_64 only, a thin file of the other width is refused by the mapper, a fat file runs the slice of the requested mode
run hello; { [ "$rc" = 70 ] && grep -q "a flat image is x86_64 only" "$G/err"; } || check "flat image with --mode i386: rc=$rc $(tail -1 "$G/err")"
run x_hello; { [ "$rc" = 70 ] && grep -q "launcher: not a Mach-O for this architecture" "$G/err"; } || check "x86_64 Mach-O in i386 mode: rc=$rc $(tail -1 "$G/err")"
MODE=x86_64
run i_hello; { [ "$rc" = 70 ] && grep -q "launcher: not a Mach-O for this architecture" "$G/err"; } || check "i386 Mach-O in x86_64 mode: rc=$rc $(tail -1 "$G/err")"
run x_hello
{ [ "$rc" = 0 ] && [ "$out" = "hello x86_64" ] && grep -q "^fex_host: guest mode=x86_64 image=mach-o$" "$G/err"; } || check "x86_64 Mach-O hello: rc=$rc out='$out'"
MODE=i386; run fat; { [ "$rc" = 0 ] && [ "$out" = "hello i386" ]; } || check "fat in i386 mode: rc=$rc out='$out' (want the i386 slice)"
MODE=x86_64; run fat; { [ "$rc" = 0 ] && [ "$out" = "hello x86_64" ]; } || check "fat in x86_64 mode: rc=$rc out='$out' (want the x86_64 slice)"
MODE=; run fat; { [ "$rc" = 0 ] && [ "$out" = "hello x86_64" ]; } || check "fat without --mode: rc=$rc out='$out' (default is x86_64)"
if [ "$fail" = 0 ]; then echo "ALL PASS"; else echo "SOME FAILED"; exit 1; fi
echo "mutation probes (slow, run separately): OUT=$OUT python3 -I src/startup/mldr/emu/fex/macos/probes.py"
