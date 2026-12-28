#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# x86_64 getdirentries64 + opendir/readdir/scanf/getopt/getline multi-utility POSIX CLI corpus
# at Release -O2 on FEX (arm64 host) with D0 comparison vs native arm64 and mutation probes.
# Compatible with /bin/bash 3.2.57. Env: OUT, MUSL, FEX_OUT, JOBS.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests/x86_64_cli_corpus}"
MUSL="${MUSL:-$REPO/build-macos/musl}"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
MLDR="$REPO/src/startup/mldr/macos"
LIBSYS="$REPO/src/startup/mldr/macos/libsystem"
CG="$HERE/i386guest"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
for t in ninja python3 perl clang c++ nm otool lipo; do command -v "$t" >/dev/null || { echo "FAIL: $t not found"; exit 2; }; done
[ -d "$MUSL/src" ] || { echo "FAIL: MUSL=$MUSL missing"; exit 2; }
export MUSL

mkdir -p "$OUT/host" "$OUT/lib" "$OUT/g/tbd"
cleanup() {
	if [ -n "${OUT:-}" ] && [ -d "$OUT" ]; then
		rm -rf "$OUT/mut_"* "$OUT/scratch_"* 2>/dev/null || true
	fi
}
trap cleanup EXIT
fail() { echo "FAIL: $*"; exit 4; }
bound() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }

echo "== 1. build fex_host (reading cached FEX_OUT read-only)"
B="$FEX_OUT/build"
[ -f "$B/FEXCore/Source/libFEXCore.a" ] || fail "cached FEX_OUT missing $B/FEXCore/Source/libFEXCore.a"
FLAGS="$(ninja -C "$B" -t commands FEXCore | grep 'Interface/Core/Core.cpp$' | sed -e 's|^[^ ]* ||' -e 's| -MD .*||' || true)"
[ -n "$FLAGS" ] || fail "cannot read FEXCore compile flags from $B"
LIBS="$(find "$B" -name '*.a' ! -name 'libJemallocLibs.a' | sort | tr '\n' ' ')"
for f in macho_map gmem binder; do
	clang -arch arm64 -O2 -Wall -Wextra -Werror -fno-builtin -fno-stack-protector -ffreestanding \
		-I"$MLDR" -I"$REPO/src/startup/mldr" -c "$MLDR/$f.c" -o "$OUT/host/$f.o"
done
clang -arch arm64 -O2 -Wall -Wextra -Werror -I"$MLDR" -c "$MLDR/guest_sys.c" -o "$OUT/host/guest_sys.o"
clang -O2 -Wall -Wextra -Werror -I"$MLDR" -c "$MLDR/winalloc.c" -o "$OUT/host/winalloc.o"

build_host() { # HOST_SRC OUT_BIN
	local hsrc="$1" hbin="$2"
	# shellcheck disable=SC2086
	eval c++ "$FLAGS" -I'"$FEX_DIR"' -I'"$MLDR"' -Wno-unused-parameter -fno-color-diagnostics \
		-o '"$hbin"' '"$hsrc"' '"$OUT/host/macho_map.o"' '"$OUT/host/gmem.o"' \
		'"$OUT/host/binder.o"' '"$OUT/host/guest_sys.o"' '"$OUT/host/winalloc.o"' $LIBS 2>"$OUT/host_build.log" || { tail -30 "$OUT/host_build.log"; return 1; }
	codesign -s - -f "$hbin" 2>/dev/null
}
HOST="$OUT/host/fex_host"
build_host "$FEX_DIR/fex_host.cpp" "$HOST" || fail "fex_host build failed"

echo "== 2. build x86_64 libSystem.B.dylib (-O2) and cli_corpus (x86_64 + arm64 reference)"
build_lib() { # LIBSYS_DIR OUT_LIB_DIR [UNPINNED]
	local ls_dir="$1" out_l="$2" unpinned="${3:-0}"
	mkdir -p "$out_l"
	MUSL_UNPINNED="$unpinned" JOBS="${JOBS:-4}" /bin/bash "$ls_dir/build.sh" "$ls_dir" "$out_l" x86_64 > "$out_l.log" 2>&1 || { tail -30 "$out_l.log"; return 1; }
}
build_lib "$LIBSYS" "$OUT/lib" 0 || fail "libSystem build failed"
LIB="$OUT/lib/libSystem.B.dylib"
[ "$(lipo -archs "$LIB")" = "x86_64" ] || fail "not x86_64 Mach-O"
[ "$(otool -L "$LIB" | tail -n +2 | wc -l | tr -d ' ')" = "1" ] || fail "private libSystem has dependencies"
if nm -u "$LIB" | grep -q .; then nm -u "$LIB"; fail "x86_64 libSystem has undefined symbols"; fi
GOT_EXP="$(nm -gU "$LIB" | awk '{print $3}' | grep -v dyld_stub_binder | LC_ALL=C sort | tr '\n' ' ')"
TBD_EXP="$(python3 -I "$LIBSYS/tbd_symbols.py" "$LIBSYS/libSystem_x86_64.tbd" | LC_ALL=C sort | tr '\n' ' ')"
[ "$GOT_EXP" = "$TBD_EXP" ] || fail "libSystem_x86_64.tbd mismatch"
DYLD_SIZES="$(otool -l "$LIB" | awk '$1 == "bind_size" || $1 == "weak_bind_size" || $1 == "lazy_bind_size" || $1 == "rebase_size" { print $1, $2 }' | LC_ALL=C sort)"
WANT_DYLD_SIZES="$(printf 'bind_size 0\nlazy_bind_size 0\nrebase_size 8\nweak_bind_size 0')"
[ "$DYLD_SIZES" = "$WANT_DYLD_SIZES" ] || fail "unexpected x86_64 libSystem dyld sizes: $DYLD_SIZES"
NEXP="$(nm -gU "$LIB" | wc -l | tr -d ' ')"

cp "$LIBSYS/libSystem_x86_64.tbd" "$OUT/g/tbd/libSystem.tbd"
X64_INC="$(clang -target x86_64-apple-macos10.12 -print-file-name=include)"
clang -target x86_64-apple-macos10.12 -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector \
	-fPIC -nostdinc -I"$LIBSYS/libc/include" -isystem "$X64_INC" \
	-c "$CG/cli_corpus.c" -o "$OUT/g/cli_corpus.o"
clang -target x86_64-apple-macos10.12 -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector \
	-fPIC -nostdinc -I"$LIBSYS/libc/include" -isystem "$X64_INC" \
	-c "$CG/cli_corpus_fs.c" -o "$OUT/g/cli_corpus_fs.o"
clang -target x86_64-apple-macos10.12 -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load -Wl,-headerpad,0x1000 \
	-L"$OUT/g/tbd" -lSystem "$OUT/g/cli_corpus.o" "$OUT/g/cli_corpus_fs.o" -o "$OUT/g/cli_corpus"
clang -arch arm64 -O2 -Wall -Wextra -Werror "$CG/cli_corpus.c" "$CG/cli_corpus_fs.c" -o "$OUT/g/cli_corpus_ref"
codesign -s - -f "$OUT/g/cli_corpus" "$OUT/g/cli_corpus_ref" 2>/dev/null
echo "  ok: x86_64 libSystem ($NEXP exports incl. dyld_stub_binder, 0 undef, 0 binds, rebase_size 8, exact tbd parity), cli_corpus built at -O2"

make_fixtures() { # DIR
	local d="$1"
	rm -rf "$d"; mkdir -p "$d/tree/sub/deep" "$d/tree/empty" "$d/many"
	{
		printf 'Zebra apple\n'
		printf 'ERR:disk timeout\n'
		printf 'alpha Beta\tgamma\n'
		printf '\n'
		printf 'ERR:net reset code42\n'
		printf 'middle '
		printf 'xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\n'
		printf 'LastNoNewline'
	} > "$d/sample.txt"
	printf 'record_alpha 42 -17 3.125\n' > "$d/scan.txt"
	printf 'stdin_tok 99 12.5\n' > "$d/stdin.txt"
	printf 'root-file-payload\n' > "$d/tree/a_root.txt"
	printf 'sub-file-123\n' > "$d/tree/sub/b_sub.txt"
	printf 'deep-entry\n' > "$d/tree/sub/deep/c_deep.txt"
	ln -sf "a_root.txt" "$d/tree/link_to_root"
	local i=0
	while [ "$i" -lt 40 ]; do
		printf 'x' > "$d/many/entry_$(printf '%02d' "$i")_padding_name"
		i=$((i + 1))
	done
}

check_core_err() {
	local err="$1" blocks
	grep -q '^fex_host: host arch=arm64 rosetta_translated=0$' "$err" || fail "($err): not native arm64"
	blocks="$(sed -n 's/^fex_host: translated_blocks=\([0-9]*\) guest_syscalls=[0-9]*$/\1/p' "$err")"
	[ "${blocks:-0}" -gt 0 ] 2>/dev/null || fail "($err): translated_blocks=${blocks:-none}"
}

run_corpus_pair() { # HOST_BIN LIB_BIN TAG
	local hbin="$1" lbin="$2" tag="$3"
	local d="$OUT/scratch_${tag}"
	make_fixtures "$d"
	local rc=0
	bound "$OUT/g/cli_corpus_ref" corpus "$d" < "$d/stdin.txt" > "$OUT/${tag}_ref.out" 2> "$OUT/${tag}_ref.err" || rc=$?
	[ "$rc" = 0 ] || return 2
	rc=0
	bound "$hbin" --mode x86_64 --libsystem "$lbin" "$OUT/g/cli_corpus" corpus "$d" < "$d/stdin.txt" > "$OUT/${tag}_gst.out" 2> "$OUT/${tag}_gst.err" || rc=$?
	if [ "$rc" = 70 ] || [ "$rc" = 124 ] || [ "$rc" = 142 ] || [ "$rc" -ge 128 ]; then return 5; fi
	[ "$rc" = 0 ] || return 3
	cmp -s "$OUT/${tag}_ref.out" "$OUT/${tag}_gst.out" || return 4
}

run_gdir_pair() { # HOST_BIN LIB_BIN TAG
	local hbin="$1" lbin="$2" tag="$3"
	local d="$OUT/scratch_${tag}"
	make_fixtures "$d"
	local rc=0
	bound "$OUT/g/cli_corpus_ref" gdir "$d/many" > "$OUT/${tag}_ref.out" 2> "$OUT/${tag}_ref.err" || rc=$?
	[ "$rc" = 0 ] || return 2
	rc=0
	bound "$hbin" --mode x86_64 --libsystem "$lbin" "$OUT/g/cli_corpus" gdir "$d/many" > "$OUT/${tag}_gst.out" 2> "$OUT/${tag}_gst.err" || rc=$?
	if [ "$rc" = 70 ] || [ "$rc" = 124 ] || [ "$rc" = 142 ] || [ "$rc" -ge 128 ]; then return 5; fi
	[ "$rc" = 0 ] || return 3
	cmp -s "$OUT/${tag}_ref.out" "$OUT/${tag}_gst.out" || return 4
}

run_gdir_guards() { # HOST_BIN LIB_BIN TAG
	local hbin="$1" lbin="$2" tag="$3"
	local d="$OUT/scratch_${tag}"
	make_fixtures "$d"
	local rc=0
	bound "$hbin" --mode x86_64 --libsystem "$lbin" "$OUT/g/cli_corpus" gdir_guards "$d/many" > "$OUT/${tag}_gst.out" 2> "$OUT/${tag}_gst.err" || rc=$?
	if [ "$rc" = 70 ] || [ "$rc" = 124 ] || [ "$rc" = 142 ] || [ "$rc" -ge 128 ]; then return 5; fi
	[ "$rc" = 0 ] || return 3
	grep -qx 'gdir_guards=fd0:-1/9,sdup:-1/9,wrap:-1/14,bpw:-1/14' "$OUT/${tag}_gst.out" || return 4
}

echo "== 3. D0 differential run on FEX (x86_64)"
run_corpus_pair "$HOST" "$LIB" "corpus" || {
	echo "FAIL: corpus diff"
	diff -u "$OUT/corpus_ref.out" "$OUT/corpus_gst.out" || true
	tail -20 "$OUT/corpus_gst.err" || true
	exit 4
}
check_core_err "$OUT/corpus_gst.err"
run_gdir_pair "$HOST" "$LIB" "gdir" || {
	echo "FAIL: gdir diff"
	diff -u "$OUT/gdir_ref.out" "$OUT/gdir_gst.out" || true
	tail -20 "$OUT/gdir_gst.err" || true
	exit 4
}
check_core_err "$OUT/gdir_gst.err"
run_gdir_guards "$HOST" "$LIB" "gdir_guards" || {
	echo "FAIL: gdir_guards failed"
	cat "$OUT/gdir_guards_gst.out" || true
	tail -20 "$OUT/gdir_guards_gst.err" || true
	exit 4
}
check_core_err "$OUT/gdir_guards_gst.err"
echo "  ok: exact D0 match (corpus + gdir + gdir_guards, native arm64)"
echo "--- corpus stdout ---"
cat "$OUT/corpus_gst.out"
echo "--- gdir stdout ---"
cat "$OUT/gdir_gst.out"
echo "--- gdir_guards stdout ---"
cat "$OUT/gdir_guards_gst.out"

echo "== 4. mutation probes"
mut_host() { # NAME MODE(corpus|gdir|gdir_guards) OLD NEW [EXPECT_RC] [STDERR_NEEDLE]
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
	build_host "$msrc" "$mbin" || fail "mutation $name did not build"
	local mrc=0
	if [ "$mode" = gdir ]; then
		run_gdir_pair "$mbin" "$LIB" "mut_$name" 2>/dev/null || mrc=$?
	elif [ "$mode" = gdir_guards ]; then
		run_gdir_guards "$mbin" "$LIB" "mut_$name" 2>/dev/null || mrc=$?
	else
		run_corpus_pair "$mbin" "$LIB" "mut_$name" 2>/dev/null || mrc=$?
	fi
	if [ -n "$expect_rc" ]; then
		[ "$mrc" = "$expect_rc" ] || fail "mutation $name unexpected rc=$mrc (want $expect_rc)"
	else
		[ "$mrc" = 3 ] || [ "$mrc" = 4 ] || fail "mutation $name unexpected rc=$mrc"
	fi
	if [ -n "$needle" ]; then
		grep -qF -- "$needle" "$OUT/mut_${name}_gst.err" || fail "mutation $name stderr missing '$needle'"
	fi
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
	cmp -s "$MUSL/$musl_rel" "$pcopy" && fail "mutation $name changed nothing"
	diff -u "$MUSL/$musl_rel" "$pcopy" | sed "s#^--- .*#--- a/$musl_rel#; s#^+++ .*#+++ b/$musl_rel#" > "$md/libc/patches/9999-mut.patch" || true
	[ -s "$md/libc/patches/9999-mut.patch" ] || fail "mutation $name empty patch"
	build_lib "$md" "$OUT/mut_lib_$name" 1 || fail "mutation $name did not build"
	local mrc=0
	run_corpus_pair "$HOST" "$OUT/mut_lib_$name/libSystem.B.dylib" "mut_$name" 2>/dev/null || mrc=$?
	[ "$mrc" = 3 ] || [ "$mrc" = 4 ] || fail "mutation $name unexpected rc=$mrc"
	echo "  ok: mutation '$name' caught (rc=$mrc)"
}

mut_lib_file() { # NAME REL_PATH OLD NEW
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
	build_lib "$md" "$OUT/mut_lib_$name" 1 || fail "mutation $name did not build"
	local mrc=0
	run_corpus_pair "$HOST" "$OUT/mut_lib_$name/libSystem.B.dylib" "mut_$name" 2>/dev/null || mrc=$?
	[ "$mrc" = 3 ] || [ "$mrc" = 4 ] || fail "mutation $name unexpected rc=$mrc"
	echo "  ok: mutation '$name' caught (rc=$mrc)"
}

mut_host gdir_allow_stdio_dup gdir_guards \
	$'case kSysGetdirentries64: {\n    if ((fd = host_fd(fdarg(a0), 0)) < 0 || guest_sys_shares_stdio(&g_sys, fdarg(a0))) {' \
	$'case kSysGetdirentries64: {\n    if ((fd = host_fd(fdarg(a0), 0)) < 0) {'
mut_host gdir_allow_fd0 gdir_guards \
	$'case kSysGetdirentries64: {\n    if ((fd = host_fd(fdarg(a0), 0)) < 0 || guest_sys_shares_stdio(&g_sys, fdarg(a0))) {' \
	$'case kSysGetdirentries64: {\n    if ((fd = host_fd(fdarg(a0), 1)) < 0) {'
mut_host gdir_drop_in_window gdir_guards \
	'!a1 || !in_window(a1, a2) || !guest_ok(a1, a2, GMEM_PROT_WRITE) ||' \
	'!a1 || !guest_ok(a1, a2, GMEM_PROT_WRITE) ||' \
	5 'outside the guest window'
mut_host gdir_drop_bp_in_window gdir_guards \
	'!a3 || !in_window(a3, sizeof(int64_t)) || !guest_ok(a3, sizeof(int64_t), GMEM_PROT_WRITE)) {' \
	'!a3 || !guest_ok(a3, sizeof(int64_t), GMEM_PROT_WRITE)) {' \
	5 'outside the guest window'
mut_host gdir_basep_corrupt gdir \
	'memcpy(guest_ptr(a3, sizeof pos), &pos, sizeof pos);' \
	'{ int64_t bad_ = 1; memcpy(guest_ptr(a3, sizeof pos), &bad_, sizeof pos); }'
mut_host gdir_zero_ret gdir \
	$'memcpy(guest_ptr(a3, sizeof pos), &pos, sizeof pos);\n      ret = static_cast<uint64_t>(n);' \
	$'memcpy(guest_ptr(a3, sizeof pos), &pos, sizeof pos);\n      ret = 0;'
mut_lib_patch sscanf_drop_match src/stdio/vfscanf.c \
	'if (dest) matches++;' \
	'if (0) matches++;'
mut_lib_file getopt_drop_optopt libc/patches/0003-getopt-darwin.patch \
	$'+	optopt = c;' \
	$'+	optopt = 0;'

echo "x86_64_cli_corpus OK"
