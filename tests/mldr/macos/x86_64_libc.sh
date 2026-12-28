#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Release -O2 x86_64 musl libc + libsystem_malloc + BSD syscall + __mod_init_func suite on FEX (D0 vs arm64).
# Env: OUT, FEX_OUT, MUSL, JOBS.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
MLDR="$REPO/src/startup/mldr/macos"
LIBSYS="$REPO/src/startup/mldr/macos/libsystem"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
MUSL="${MUSL:-$REPO/build-macos/musl}"
OUT="${OUT:-$REPO/build-macos/tests/x86_64_libc}"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
for t in ninja python3 perl clang c++; do command -v "$t" >/dev/null || { echo "FAIL: $t not found"; exit 2; }; done
[ -d "$MUSL/src" ] || { echo "FAIL: MUSL=$MUSL missing"; exit 2; }
export MUSL

mkdir -p "$OUT/host" "$OUT/lib" "$OUT/g" "$OUT/work_ref" "$OUT/work_gst"
cleanup() {
	if [ -n "${OUT:-}" ] && [ -d "$OUT" ]; then
		rm -rf "$OUT/mut_"* "$OUT/work_m" 2>/dev/null || true
	fi
}
trap cleanup EXIT
fail() { echo "FAIL: $*"; exit 4; }
bound() { perl -e 'alarm 25; exec @ARGV' -- "$@"; }

echo "===== x86_64 musl libc + libsystem_malloc under FEX (arm64 host, -O2)"
env BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$OUT/host" MLDR_DIR="$MLDR" JOBS="${JOBS:-4}" \
	"$FEX_DIR/run.sh" > "$OUT/host.log" 2>&1 || { tail -30 "$OUT/host.log"; exit 1; }
HOST="$OUT/host/fex_host"
B="$FEX_OUT/build"
FLAGS="$(ninja -C "$B" -t commands FEXCore | grep 'Interface/Core/Core.cpp$' | sed -e 's|^[^ ]* ||' -e 's| -MD .*||' || true)"
[ -n "$FLAGS" ] || fail "cannot read FEXCore compile flags from $B"
LIBS="$(find "$B" -name '*.a' ! -name 'libJemallocLibs.a' | sort | tr '\n' ' ')"

build_host() { # HOST_SRC OUT_BIN
	local hsrc="$1" hbin="$2"
	# shellcheck disable=SC2086
	eval c++ "$FLAGS" -I'"$FEX_DIR"' -I'"$MLDR"' -Wno-unused-parameter -fno-color-diagnostics \
		-o '"$hbin"' '"$hsrc"' '"$OUT/host/macho_map.o"' '"$OUT/host/gmem.o"' \
		'"$OUT/host/binder.o"' '"$OUT/host/guest_sys.o"' '"$OUT/host/winalloc.o"' $LIBS 2>"$OUT/host_build.log" || { tail -30 "$OUT/host_build.log"; return 1; }
	codesign -s - -f "$hbin" 2>/dev/null
}

build_lib() { # LIBSYS_DIR OUT_LIB_DIR [UNPINNED]
	local ls_dir="$1" out_l="$2" unpinned="${3:-0}"
	mkdir -p "$out_l"
	MUSL_UNPINNED="$unpinned" JOBS="${JOBS:-4}" /bin/bash "$ls_dir/build.sh" "$ls_dir" "$out_l" x86_64 > "$out_l.log" 2>&1 || { tail -30 "$out_l.log"; return 1; }
}

build_lib "$LIBSYS" "$OUT/lib" 0 || fail "x86_64 libSystem build failed"
LIB="$OUT/lib/libSystem.B.dylib"
[ "$(lipo -archs "$LIB")" = "x86_64" ] || fail "not x86_64 Mach-O"
[ "$(otool -L "$LIB" | tail -n +2 | wc -l | tr -d ' ')" = "1" ] || fail "private libSystem has dependencies"
if nm -u "$LIB" | grep -q .; then nm -u "$LIB"; fail "x86_64 libSystem has undefined symbols"; fi
GOT_EXP="$(nm -gU "$LIB" | awk '{print $3}' | grep -v dyld_stub_binder | LC_ALL=C sort | tr '\n' ' ')"
TBD_EXP="$(python3 -I "$LIBSYS/tbd_symbols.py" "$LIBSYS/libSystem_x86_64.tbd" | LC_ALL=C sort | tr '\n' ' ')"
[ "$GOT_EXP" = "$TBD_EXP" ] || fail "libSystem_x86_64.tbd mismatch"
NEXP="$(nm -gU "$LIB" | wc -l | tr -d ' ')"
DYLD_SIZES="$(otool -l "$LIB" | awk '$1 == "bind_size" || $1 == "weak_bind_size" || $1 == "lazy_bind_size" || $1 == "rebase_size" { print $1, $2 }' | LC_ALL=C sort)"
WANT_DYLD_SIZES="$(printf 'bind_size 0\nlazy_bind_size 0\nrebase_size 8\nweak_bind_size 0')"
[ "$DYLD_SIZES" = "$WANT_DYLD_SIZES" ] || fail "unexpected x86_64 libSystem dyld sizes: $DYLD_SIZES"
echo "  ok: x86_64 libSystem.B.dylib ($NEXP exports incl. dyld_stub_binder, 0 undef, 0 binds, rebase_size 8, exact tbd parity)"

mkdir -p "$OUT/g/tbd"
cp "$LIBSYS/libSystem_x86_64.tbd" "$OUT/g/tbd/libSystem.tbd"
X64_INC="$(clang -target x86_64-apple-macos10.12 -print-file-name=include)"
clang -target x86_64-apple-macos10.12 -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector -nostdlib \
	-nostdinc -I"$LIBSYS/libc/include" -isystem "$X64_INC" \
	-Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load -Wl,-headerpad,0x1000 \
	-L"$OUT/g/tbd" -lSystem "$HERE/x86guest/libc_test.c" -o "$OUT/g/libc_test"
clang -arch arm64 -O2 -fno-builtin -Wall -Wextra -Werror -Wno-deprecated-declarations \
	"$HERE/x86guest/libc_test.c" -o "$OUT/g/libc_test_ref"
codesign -s - -f "$OUT/g/libc_test" "$OUT/g/libc_test_ref" 2>/dev/null

ln -sf "target_name.txt" "$OUT/link_ref"
ln -sf "target_name.txt" "$OUT/link_gst"
printf 'tok42 99 12.5\n' > "$OUT/stdin.txt"

run_main_pair() { # HOST_BIN LIB_BIN TAG
	local hbin="$1" lbin="$2" tag="$3"
	rm -rf "$OUT/work_ref" "$OUT/work_gst"; mkdir -p "$OUT/work_ref" "$OUT/work_gst"
	local rc=0
	X64_LIBC_TEST=hello_env bound "$OUT/g/libc_test_ref" "$OUT/work_ref" "$OUT/link_ref" < "$OUT/stdin.txt" > "$OUT/${tag}_ref.out" 2> "$OUT/${tag}_ref.err" || rc=$?
	[ "$rc" = 0 ] || return 2
	rc=0
	X64_LIBC_TEST=hello_env bound "$hbin" --libsystem "$lbin" "$OUT/g/libc_test" "$OUT/work_gst" "$OUT/link_gst" < "$OUT/stdin.txt" > "$OUT/${tag}_gst.out" 2> "$OUT/${tag}_gst.err" || rc=$?
	if [ "$rc" = 70 ] || [ "$rc" = 124 ] || [ "$rc" = 142 ] || [ "$rc" -ge 128 ]; then return 5; fi
	[ "$rc" = 0 ] || return 3
	cmp -s "$OUT/${tag}_ref.out" "$OUT/${tag}_gst.out" || return 4
}

run_pty_cmd() {
	python3 -I - "$@" <<'PY'
import os, pty, subprocess, sys
master, slave = pty.openpty()
try:
    p = subprocess.run(sys.argv[1:], stdin=slave, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=25)
    sys.stdout.buffer.write(p.stdout)
    sys.stderr.buffer.write(p.stderr)
    sys.exit(p.returncode)
except subprocess.TimeoutExpired:
    sys.stderr.write("pty command timed out\n")
    sys.exit(124)
finally:
    os.close(slave)
    os.close(master)
PY
}

run_pty_pair() { # HOST_BIN LIB_BIN TAG
	local hbin="$1" lbin="$2" tag="$3"
	local rc=0
	run_pty_cmd "$OUT/g/libc_test_ref" pty > "$OUT/${tag}_pty_ref.out" 2> "$OUT/${tag}_pty_ref.err" || rc=$?
	[ "$rc" = 0 ] || return 2
	rc=0
	run_pty_cmd "$hbin" --libsystem "$lbin" "$OUT/g/libc_test" pty > "$OUT/${tag}_pty_gst.out" 2> "$OUT/${tag}_pty_gst.err" || rc=$?
	if [ "$rc" = 70 ] || [ "$rc" = 124 ] || [ "$rc" = 142 ] || [ "$rc" -ge 128 ]; then return 5; fi
	[ "$rc" = 0 ] || return 3
	cmp -s "$OUT/${tag}_pty_ref.out" "$OUT/${tag}_pty_gst.out" || return 4
}

run_guards() { # HOST_BIN LIB_BIN TAG
	local hbin="$1" lbin="$2" tag="$3"
	mkdir -p "$OUT/work_gst"
	local rc=0
	bound "$hbin" --libsystem "$lbin" "$OUT/g/libc_test" guards "$OUT/work_gst" < /dev/null > "$OUT/${tag}_gd.out" 2> "$OUT/${tag}_gd.err" || rc=$?
	if [ "$rc" = 70 ] || [ "$rc" = 124 ] || [ "$rc" = 142 ] || [ "$rc" -ge 128 ]; then return 5; fi
	[ "$rc" = 0 ] || return 3
	grep -qx 'guards=-1/9,-1/9,-1/14,-1/14,-1/14,-1/14,-1/14,-1/14,-1/14,-1/9,-1/14' "$OUT/${tag}_gd.out" || return 4
}

m_rc=0; run_main_pair "$HOST" "$LIB" "main" || m_rc=$?
[ "$m_rc" = 0 ] || {
	diff -u "$OUT/main_ref.out" "$OUT/main_gst.out" 2>/dev/null || true
	tail -20 "$OUT/main_ref.err" "$OUT/main_gst.err" 2>/dev/null || true
	fail "D0 main mismatch (rc=$m_rc)"
}
grep -q '^fex_host: host arch=arm64 rosetta_translated=0$' "$OUT/main_gst.err" || fail "not native arm64"
BLOCKS="$(sed -n 's/^fex_host: translated_blocks=\([0-9]*\) .*/\1/p' "$OUT/main_gst.err")"
[ -n "$BLOCKS" ] && [ "$BLOCKS" -gt 0 ] || fail "translated_blocks not > 0"
echo "  ok: D0 main stdout exact match ($(wc -l < "$OUT/main_gst.out" | tr -d ' ') lines, rc=0, translated_blocks=$BLOCKS)"
cat "$OUT/main_gst.out"

run_pty_pair "$HOST" "$LIB" "main" || {
	diff -u "$OUT/main_pty_ref.out" "$OUT/main_pty_gst.out" || true
	tail -20 "$OUT/main_pty_gst.err" || true
	fail "D0 pty TIOCGETA mismatch"
}
echo "  ok: D0 pty TIOCGETA_64 exact match"

run_guards "$HOST" "$LIB" "main" || {
	cat "$OUT/main_gd.out" || true
	tail -20 "$OUT/main_gd.err" || true
	fail "guards failed"
}
echo "  ok: wraparound EFAULT / stdio EBADF guards exact match"

echo "== mutation probes"
mut_host() { # NAME MODE(main|pty|guards) OLD NEW [EXPECT_RC] [STDERR_NEEDLE]
	local name="$1" mode="$2" old="$3" new="$4" expect_rc="${5:-}" needle="${6:-}"
	local msrc="$OUT/mut_${name}.cpp" mbin="$OUT/mut_host_${name}"
	python3 -I - "$FEX_DIR/fex_host.cpp" "$msrc" "$old" "$new" <<'PY' || fail "mutation $name anchor check failed"
import sys
src, dst, old, new = sys.argv[1:]
text = open(src).read()
n = text.count(old)
if n != 1:
    print(f"anchor count={n} (expected 1)", file=sys.stderr)
    sys.exit(4)
open(dst, "w").write(text.replace(old, new, 1))
PY
	cmp -s "$FEX_DIR/fex_host.cpp" "$msrc" && fail "mutation $name changed nothing"
	build_host "$msrc" "$mbin" || fail "mutation $name build failed"
	local mrc=0 errf=""
	if [ "$mode" = pty ]; then
		run_pty_pair "$mbin" "$LIB" "mut_$name" 2>/dev/null || mrc=$?
		errf="$OUT/mut_${name}_pty_gst.err"
	elif [ "$mode" = guards ]; then
		run_guards "$mbin" "$LIB" "mut_$name" 2>/dev/null || mrc=$?
		errf="$OUT/mut_${name}_gd.err"
	else
		run_main_pair "$mbin" "$LIB" "mut_$name" 2>/dev/null || mrc=$?
		errf="$OUT/mut_${name}_gst.err"
	fi
	if [ -n "$expect_rc" ]; then
		[ "$mrc" = "$expect_rc" ] || fail "mutation $name unexpected rc=$mrc (want $expect_rc)"
	else
		[ "$mrc" = 3 ] || [ "$mrc" = 4 ] || fail "mutation $name unexpected rc=$mrc"
	fi
	if [ -n "$needle" ]; then
		grep -qF -- "$needle" "$errf" || fail "mutation $name stderr missing '$needle'"
	fi
	echo "  ok: mutation '$name' caught (rc=$mrc)"
}

mut_lib_file() { # NAME REL OLD NEW
	local name="$1" rel="$2" old="$3" new="$4"
	local md="$OUT/mut_ls_$name"
	rm -rf "$md"; cp -R "$LIBSYS" "$md"
	python3 -I - "$LIBSYS/$rel" "$md/$rel" "$old" "$new" <<'PY' || fail "mutation $name anchor check failed"
import sys
src, dst, old, new = sys.argv[1:]
text = open(src).read()
n = text.count(old)
if n != 1:
    print(f"anchor count={n} (expected 1)", file=sys.stderr)
    sys.exit(4)
open(dst, "w").write(text.replace(old, new, 1))
PY
	cmp -s "$LIBSYS/$rel" "$md/$rel" && fail "mutation $name changed nothing"
	build_lib "$md" "$OUT/mut_lib_$name" 1 || fail "mutation $name build failed"
	local mrc=0
	run_main_pair "$HOST" "$OUT/mut_lib_$name/libSystem.B.dylib" "mut_$name" 2>/dev/null || mrc=$?
	[ "$mrc" = 3 ] || [ "$mrc" = 4 ] || fail "mutation $name unexpected rc=$mrc"
	echo "  ok: mutation '$name' caught (rc=$mrc)"
}

mut_lib_patch() { # NAME MUSL_REL OLD NEW
	local name="$1" musl_rel="$2" old="$3" new="$4"
	local md="$OUT/mut_ls_$name" pcopy="$OUT/mut_musl_$name.c"
	rm -rf "$md"; cp -R "$LIBSYS" "$md"
	python3 -I - "$MUSL/$musl_rel" "$pcopy" "$old" "$new" <<'PY' || fail "mutation $name anchor check failed"
import sys
src, dst, old, new = sys.argv[1:]
text = open(src).read()
n = text.count(old)
if n != 1:
    print(f"anchor count={n} (expected 1)", file=sys.stderr)
    sys.exit(4)
open(dst, "w").write(text.replace(old, new, 1))
PY
	diff -u "$MUSL/$musl_rel" "$pcopy" | sed "s#^--- .*#--- a/$musl_rel#; s#^+++ .*#+++ b/$musl_rel#" > "$md/libc/patches/9999-mut.patch" || true
	[ -s "$md/libc/patches/9999-mut.patch" ] || fail "mutation $name empty patch"
	build_lib "$md" "$OUT/mut_lib_$name" 1 || fail "mutation $name build failed"
	local mrc=0
	run_main_pair "$HOST" "$OUT/mut_lib_$name/libSystem.B.dylib" "mut_$name" 2>/dev/null || mrc=$?
	[ "$mrc" = 3 ] || [ "$mrc" = 4 ] || fail "mutation $name unexpected rc=$mrc"
	echo "  ok: mutation '$name' caught (rc=$mrc)"
}

mut_host tiocgeta64_corrupt pty \
	'if (!a2 || !in_window(a2, sizeof t) || !guest_ok(a2, sizeof t, GMEM_PROT_WRITE)) err = EFAULT;
      else { GuestMemAccess ma(a2, sizeof t); memcpy(guest_ptr(a2, sizeof t), &t, sizeof t); }' \
	'if (!a2 || !in_window(a2, sizeof t) || !guest_ok(a2, sizeof t, GMEM_PROT_WRITE)) err = EFAULT;
      else { t.c_ispeed += 1; GuestMemAccess ma(a2, sizeof t); memcpy(guest_ptr(a2, sizeof t), &t, sizeof t); }'
mut_host getentropy_allow_257 main \
	'err = EINVAL; // live macOS 26 returns EINVAL for buflen > 256 (man 2 getentropy says EIO)' \
	'break; /* mutated: allow >256 */'
mut_host getentropy_drop_in_window guards \
	'if (!a0 || !in_window(a0, a1) || !guest_ok(a0, a1, GMEM_PROT_WRITE)) {' \
	'if (!a0 || !guest_ok(a0, a1, GMEM_PROT_WRITE)) {' \
	5 'outside the guest window'
mut_host gdir_allow_stdio_dup guards \
	'case kSysGetdirentries64: {
    if ((fd = host_fd(fdarg(a0), 0)) < 0 || guest_sys_shares_stdio(&g_sys, fdarg(a0))) {' \
	'case kSysGetdirentries64: {
    if ((fd = host_fd(fdarg(a0), 0)) < 0) {'
mut_host mod_init64_skip main \
	'else collect_mod_init_funcs64(img, g_init_fns64);' \
	'else (void)img;'
mut_lib_file setjmp64_drop_r12 "libc/glue/setjmp_x86_64.s" \
	'movq %r12, 16(%rdi)' \
	'nop'
mut_lib_patch sscanf_drop_match src/stdio/vfscanf.c \
	'if (dest) matches++;' \
	'if (0) matches++;'
mut_lib_file getopt_drop_optopt "libc/patches/0003-getopt-darwin.patch" \
	$'+	optopt = c;' \
	$'+	optopt = 0;'

echo "x86_64_libc OK"
