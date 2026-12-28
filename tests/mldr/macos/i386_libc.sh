#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Release -O2 i386 musl libc + libsystem_malloc + BSD syscall suite on FEX (D0 differential vs native arm64).
# Includes 4 fast mutation probes: TIOCGETA layout/cmd, getentropy > 256, setjmp ebx restore, malloc 16-byte header.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
MLDR="$REPO/src/startup/mldr/macos"
LIBSYS_DIR="$REPO/src/startup/mldr/macos/libsystem"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
MUSL="${MUSL:-$REPO/build-macos/musl}"
LD64="${LD64:-$REPO/build-macos/toolchain/prefix/bin/powerpc-apple-darwin8-ld}"
OUT="${OUT:-$REPO/build-macos/tests/i386_libc}"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
[ -x "$LD64" ] || { echo "FAIL: no cctools-port ld64 at $LD64"; exit 2; }
export LD64 MUSL
mkdir -p "$OUT/host" "$OUT/lib" "$OUT/work_ref" "$OUT/work_gst"
fail() { echo "FAIL: $*"; exit 4; }

echo "===== i386 musl libc + libsystem_malloc under FEX (arm64 host, -O2)"
env BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$OUT/host" MLDR_DIR="$MLDR" JOBS="${JOBS:-4}" "$FEX_DIR/run.sh" > "$OUT/host.log" 2>&1 || { tail -30 "$OUT/host.log"; exit 1; }
HOST="$OUT/host/fex_host"
B="$FEX_OUT/build"
FLAGS="$(ninja -C "$B" -t commands FEXCore | grep 'Interface/Core/Core.cpp$' | sed -e 's|^[^ ]* ||' -e 's| -MD .*||' || true)"
LIBS="$(find "$B" -name '*.a' ! -name 'libJemallocLibs.a' | sort | tr '\n' ' ')"

"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$OUT/lib" i386 > "$OUT/lib.log" 2>&1 || { cat "$OUT/lib.log"; exit 1; }
LIB="$OUT/lib/libSystem.B.dylib"
if nm -u "$LIB" | grep -q .; then nm -u "$LIB"; fail "libSystem.B.dylib has undefined symbols"; fi
GOT_EXP="$(nm -gU "$LIB" | awk '{print $3}' | grep -v dyld_stub_binder | LC_ALL=C sort | tr '\n' ' ')"
TBD_EXP="$(sed -n '/symbols:/,/\]/p' "$LIBSYS_DIR/libSystem_i386.tbd" | tr -d ' \n' | sed 's/symbols:\[//; s/\]//' | tr ',' '\n' | LC_ALL=C sort | tr '\n' ' ')"
[ "$GOT_EXP" = "$TBD_EXP" ] || fail "libSystem_i386.tbd mismatch"
echo "  ok: built i386 libSystem.B.dylib (nm -u empty, tbd parity ok)"

clang -target i386-apple-macos10.6 -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector \
	-fPIC -I"$LIBSYS_DIR/libc/include" -c "$HERE/i386guest/libc_test.c" -o "$OUT/libc_test.o"
"$LD64" -arch i386 -macosx_version_min 10.6 -e _main -bind_at_load -headerpad 0x1000 \
	-o "$OUT/libc_test" "$OUT/libc_test.o" "$LIB"

clang -arch arm64 -O2 -fno-builtin -Wall -Wextra -Wno-deprecated-declarations "$HERE/i386guest/libc_test.c" -o "$OUT/libc_test_ref"
codesign -s - -f "$OUT/libc_test_ref" 2>/dev/null

ln -sf "target_name.txt" "$OUT/link_ref"
ln -sf "target_name.txt" "$OUT/link_gst"
rm -rf "$OUT/work_ref" "$OUT/work_gst"; mkdir -p "$OUT/work_ref" "$OUT/work_gst"

rc=0; I386_LIBC_TEST=hello_env perl -e 'alarm 25; exec @ARGV' "$OUT/libc_test_ref" "$OUT/work_ref" "$OUT/link_ref" > "$OUT/ref.out" 2> "$OUT/ref.err" < /dev/null || rc=$?
[ "$rc" = 0 ] || fail "arm64 ref rc=$rc out=$(cat "$OUT/ref.out") err=$(cat "$OUT/ref.err")"
rc=0; I386_LIBC_TEST=hello_env perl -e 'alarm 25; exec @ARGV' "$HOST" --mode i386 --libsystem "$LIB" "$OUT/libc_test" "$OUT/work_gst" "$OUT/link_gst" > "$OUT/gst.out" 2> "$OUT/gst.err" < /dev/null || rc=$?
[ "$rc" = 0 ] || fail "i386 guest rc=$rc out=$(cat "$OUT/gst.out") err=$(tail -5 "$OUT/gst.err")"
grep -q '^fex_host: host arch=arm64 rosetta_translated=0$' "$OUT/gst.err" || fail "not native arm64"
if ! diff -u "$OUT/ref.out" "$OUT/gst.out"; then fail "D0 stdout mismatch"; fi
echo "  ok: D0 differential stdout exact match ($(wc -l < "$OUT/gst.out" | tr -d ' ') lines, rc=0)"

run_pty() {
	python3 - "$@" <<'PY'
import os, pty, subprocess, sys
master, slave = pty.openpty()
try:
    p = subprocess.run(sys.argv[1:], stdin=slave, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=25)
    sys.stdout.buffer.write(p.stdout)
    sys.exit(p.returncode)
finally:
    os.close(slave)
    os.close(master)
PY
}
rc=0; run_pty "$OUT/libc_test_ref" pty > "$OUT/pty_ref.out" || rc=$?
[ "$rc" = 0 ] || fail "pty ref rc=$rc out=$(cat "$OUT/pty_ref.out")"
rc=0; run_pty "$HOST" --mode i386 --libsystem "$LIB" "$OUT/libc_test" pty > "$OUT/pty_gst.out" || rc=$?
[ "$rc" = 0 ] || fail "pty guest rc=$rc out=$(cat "$OUT/pty_gst.out")"
if ! diff -u "$OUT/pty_ref.out" "$OUT/pty_gst.out"; then fail "D0 pty TIOCGETA mismatch"; fi
echo "  ok: D0 pty TIOCGETA termios translation exact match"

# Mutation probe 1: TIOCGETA c_ispeed offset wrong in fex_host.cpp
mut_host() {
	local name="$1" py="$2" mode="$3" src="$OUT/fex_host_$1.cpp" bin="$OUT/fex_host_$1" rc=0
	cp "$FEX_DIR/fex_host.cpp" "$src"
	python3 -c "$py" "$src"
	cmp -s "$FEX_DIR/fex_host.cpp" "$src" && fail "mutation $name changed nothing"
	# shellcheck disable=SC2086
	eval c++ "$FLAGS" -I'"$FEX_DIR"' -I'"$MLDR"' -Wno-unused-parameter -fno-color-diagnostics \
		-o '"$bin"' '"$src"' '"$OUT/host/macho_map.o"' '"$OUT/host/gmem.o"' \
		'"$OUT/host/binder.o"' '"$OUT/host/guest_sys.o"' $LIBS 2>"$bin.log" || { cat "$bin.log"; fail "mutation $name build failed"; }
	codesign -s - -f "$bin" 2>/dev/null
	if [ "$mode" = pty ]; then
		run_pty "$bin" --mode i386 --libsystem "$LIB" "$OUT/libc_test" pty > "$OUT/m_$name.out" || rc=$?
		if [ "$rc" = 0 ] && cmp -s "$OUT/pty_ref.out" "$OUT/m_$name.out"; then fail "mutation $name escaped"; fi
	else
		rm -rf "$OUT/work_m"; mkdir -p "$OUT/work_m"
		I386_LIBC_TEST=hello_env perl -e 'alarm 25; exec @ARGV' "$bin" --mode i386 --libsystem "$LIB" "$OUT/libc_test" "$OUT/work_m" "$OUT/link_gst" > "$OUT/m_$name.out" 2> "$OUT/m_$name.err" < /dev/null || rc=$?
		if [ "$rc" = 0 ] && cmp -s "$OUT/ref.out" "$OUT/m_$name.out"; then fail "mutation $name escaped"; fi
	fi
	echo "  ok: mutation '$name' caught (rc=$rc)"
}

mut_host tiocgeta_speed_off \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("put32(36, t.c_ispeed);", "put32(36, t.c_ispeed + 1);", 1); assert s1!=s; p.write_text(s1)' pty

mut_host getentropy_allow_257 \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("err = EINVAL; // live macOS 26 returns EINVAL for buflen > 256 (man 2 getentropy says EIO)", "break; /* mutated: allow >256 */", 1); assert s1!=s; p.write_text(s1)' dir

# Mutation probe 3: setjmp drops ebx save
mut_lib() {
	local name="$1" target="$2" py="$3" copy="$OUT/ls_$1" libd="$OUT/lib_$1" rc=0
	rm -rf "$copy" "$libd"; cp -R "$LIBSYS_DIR" "$copy"; mkdir -p "$libd"
	python3 -c "$py" "$copy/$target"
	cmp -s "$LIBSYS_DIR/$target" "$copy/$target" && fail "mutation $name changed nothing"
	"$copy/build.sh" "$copy" "$libd" i386 > "$libd.log" 2>&1 || { cat "$libd.log"; fail "mutation $name build failed"; }
	rm -rf "$OUT/work_m"; mkdir -p "$OUT/work_m"
	I386_LIBC_TEST=hello_env perl -e 'alarm 25; exec @ARGV' "$HOST" --mode i386 --libsystem "$libd/libSystem.B.dylib" "$OUT/libc_test" "$OUT/work_m" "$OUT/link_gst" > "$OUT/m_$name.out" 2> "$OUT/m_$name.err" < /dev/null || rc=$?
	if [ "$rc" = 0 ] && cmp -s "$OUT/ref.out" "$OUT/m_$name.out"; then fail "mutation $name escaped"; fi
	echo "  ok: mutation '$name' caught (rc=$rc)"
}

mut_lib moddi3_divisor_sign "libc/glue/divdi3_i386.c" \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("return (s64)(n < 0 ? 0ull - r : r);", "return (s64)(d < 0 ? 0ull - r : r);", 1); assert s1!=s; p.write_text(s1)'
{ diff "$OUT/ref.out" "$OUT/m_moddi3_divisor_sign.out" || true; } | grep -q '^> div64' || fail "moddi3 mutant failed for another reason"

mut_lib umoddi3_hidden "libSystem_i386.tbd" \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("___umoddi3, ", "", 1); assert s1!=s; p.write_text(s1)'

mut_lib setjmp_drop_ebx "libc/glue/setjmp_i386.s" \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("movl %ebx, 0(%eax)", "nop", 1); assert s1!=s; p.write_text(s1)'

mut_lib malloc_8byte_hdr "libsystem_malloc.c" \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("struct blk { size_t size, state, pad0, pad1; };", "struct blk { size_t size, state; };", 1).replace("_Static_assert(sizeof(struct blk) == 16, \"block header must stay 16 bytes\");", "", 1); assert s1!=s; p.write_text(s1)'

echo "i386_libc OK"
