#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# PR #73: BE 32-bit getdirentries64 + opendir/readdir/scanf/getopt/getline multi-utility POSIX CLI corpus
# at Release -O2 on Dolphin (interpreter, cached, jit) with D0 comparison vs native arm64 and mutation probes.
# Env: OUT, MUSL, PPC_OUT, PPC_PREFIX, JOBS, CORES.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/ppc_cli_corpus}"
MUSL="${MUSL:-$REPO/build-macos/musl}"
PPC_OUT="${PPC_OUT:-$REPO/build-macos/ppc}"
PPC_PREFIX="${PPC_PREFIX:-$REPO/build-macos/toolchain/prefix}"
CORES="${CORES:-interpreter cached jit}"
LIBSYS="$REPO/src/startup/mldr/macos/libsystem"
MLDR="$REPO/src/startup/mldr/macos"
PG="$HERE/ppcguest"
T=powerpc-apple-darwin8
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
for t in cmake ninja python3 perl clang; do command -v "$t" >/dev/null || { echo "FAIL: $t not found"; exit 2; }; done
for t in gcc as ld nm dyldinfo; do [ -x "$PPC_PREFIX/bin/$T-$t" ] || { echo "FAIL: $PPC_PREFIX/bin/$T-$t missing"; exit 2; }; done
[ -d "$MUSL/src" ] || { echo "FAIL: MUSL=$MUSL missing"; exit 2; }
export PATH="$PPC_PREFIX/bin:$PATH"

LOCK_DIR=/tmp/agent-locks
mkdir -p "$LOCK_DIR" "$OUT"
cleanup() {
	if [ -n "${OUT:-}" ] && [ -d "$OUT" ]; then
		rm -rf "$OUT/mut_"* "$OUT/scratch_"* 2>/dev/null || true
	fi
}
trap cleanup EXIT
fail() { echo "FAIL: $*"; exit 4; }
bound() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }

echo "== 1. build ppcg_host (copying cached dolphin-ppc under lock so cached PPC_OUT is never mutated)"
LOCAL_PPC="$OUT/ppc"
mkdir -p "$LOCAL_PPC"
if [ ! -f "$LOCAL_PPC/dolphin-ppc/.darwin-patched" ]; then
	if [ -f "$PPC_OUT/dolphin-ppc/.darwin-patched" ]; then
		lockf -t 1200 "$LOCK_DIR/darling-ppc-build.lock" cp -R "$PPC_OUT/dolphin-ppc" "$LOCAL_PPC/dolphin-ppc"
	fi
fi
build_ppcg() { # MLDR_DIR HOST_SRC
	lockf -t 1200 "$LOCK_DIR/darling-ppc-build.lock" env BUILD_ONLY=1 OUT="$LOCAL_PPC" PPC_EXTRA_TARGETS=ppcg_host \
		PPCG_HOST_SRC="$2" PPCG_MLDR_DIR="$1" JOBS="${JOBS:-4}" \
		"$REPO/src/startup/mldr/emu/ppc/macos/run.sh" > "$OUT/host.log" 2>&1 || { tail -30 "$OUT/host.log"; return 1; }
}
build_ppcg "$MLDR" "$PG/ppcg_host.c"
HOST="$LOCAL_PPC/build/ppcg_host"

echo "== 2. build musl-based PPC libSystem.B.dylib (-O2) and cli_corpus (PPC + arm64 reference)"
build_lib() { # LIBSYS_DIR OUT_LIB_DIR
	local ls_dir="$1" out_l="$2"
	mkdir -p "$out_l"
	ARCH=ppc PPC_PREFIX="$PPC_PREFIX" JOBS="${JOBS:-4}" /bin/bash "$ls_dir/libc/build_libc.sh" "$MUSL" "$out_l" > "$OUT/libc.log" 2>&1 || { tail -30 "$OUT/libc.log"; return 1; }
	"$T-gcc" -O2 -mlong-double-64 -fPIC -fno-common -fno-stack-protector -ffreestanding -fno-builtin \
		-c "$ls_dir/libsystem_malloc.c" -o "$out_l/libsystem_malloc.o"
	"$T-gcc" -O2 -mlong-double-64 -fPIC -fno-common -fno-stack-protector -ffreestanding -fno-builtin \
		-c "$ls_dir/libsystem_st.c" -o "$out_l/libsystem_st.o"
	"$T-as" -arch ppc -o "$out_l/libsystem_ppc.o" "$PG/libsystem_ppc.s"
	"$T-as" -arch ppc -o "$out_l/setjmp_ppc.o" "$ls_dir/libc/glue/setjmp_ppc.s"
	python3 -I "$ls_dir/tbd_symbols.py" "$ls_dir/libSystem_ppc.tbd" > "$out_l/exports.txt"
	"$T-ld" -arch ppc -dylib -macosx_version_min 10.6 -install_name /usr/lib/libSystem.B.dylib -exported_symbols_list "$out_l/exports.txt" \
		-o "$out_l/libSystem.B.dylib" "$out_l/libsystem_ppc.o" "$out_l/libsystem_malloc.o" "$out_l/libsystem_st.o" "$out_l/setjmp_ppc.o" $(cat "$out_l/libc/gen/objs.txt")
}
build_lib "$LIBSYS" "$OUT/lib"
LIB="$OUT/lib/libSystem.B.dylib"
[ -z "$("$T-nm" -u "$LIB")" ] || fail "PPC libSystem has undefined symbols: $("$T-nm" -u "$LIB")"
"$T-dyldinfo" -weak_bind "$LIB" | grep -q 'no weak binding' || fail "PPC libSystem emitted weak bindings"
"$T-dyldinfo" -lazy_bind "$LIB" | grep -q 'no compressed lazy binding info' || fail "PPC libSystem emitted lazy bindings"
! "$T-nm" -gU "$LIB" | grep -qE '(^| )(saveGPR|restGPR|restGPRx)$' || fail "PPC libSystem exported private GPR helpers"

mkdir -p "$OUT/g"
"$T-as" -arch ppc -o "$OUT/g/crt_libc.o" "$PG/crt_ppc_libc.s"
"$T-gcc" -O2 -mlong-double-64 -fPIC -fno-common -fno-stack-protector -ffreestanding -fno-builtin -nostdinc \
	-I"$LIBSYS/libc/include" -isystem "$("$T-gcc" -print-file-name=include)" \
	-c "$PG/cli_corpus.c" -o "$OUT/g/cli_corpus.o"
"$T-gcc" -O2 -mlong-double-64 -fPIC -fno-common -fno-stack-protector -ffreestanding -fno-builtin -nostdinc \
	-I"$LIBSYS/libc/include" -isystem "$("$T-gcc" -print-file-name=include)" \
	-c "$PG/cli_corpus_fs.c" -o "$OUT/g/cli_corpus_fs.o"
"$T-ld" -arch ppc -macosx_version_min 10.6 -e start -pagezero_size 0x4000 \
	-o "$OUT/g/cli_corpus" "$OUT/g/crt_libc.o" "$OUT/g/cli_corpus.o" "$OUT/g/cli_corpus_fs.o" "$LIB"
clang -arch arm64 -O2 -Wall -Wextra -Werror "$PG/cli_corpus.c" "$PG/cli_corpus_fs.c" -o "$OUT/g/cli_corpus_ref"
codesign -s - -f "$OUT/g/cli_corpus_ref" 2>/dev/null
echo "  ok: PPC libSystem ($("$T-nm" -gU "$LIB" | wc -l | tr -d ' ') exports, 0 undefined, no weak/lazy binds, private GPR helpers), cli_corpus built at -O2"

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

run_corpus_pair() { # HOST_BIN LIB_BIN TAG
	local hbin="$1" lbin="$2" tag="$3"
	local d="$OUT/scratch_${tag}"
	make_fixtures "$d"
	local rc=0
	bound "$OUT/g/cli_corpus_ref" corpus "$d" < "$d/stdin.txt" > "$OUT/${tag}_ref.out" 2> "$OUT/${tag}_ref.err" || rc=$?
	[ "$rc" = 0 ] || return 2
	rc=0
	bound "$hbin" --libsystem "$lbin" "$OUT/g/cli_corpus" corpus "$d" < "$d/stdin.txt" > "$OUT/${tag}_gst.out" 2> "$OUT/${tag}_gst.err" || rc=$?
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
	bound "$hbin" --libsystem "$lbin" "$OUT/g/cli_corpus" gdir "$d/many" > "$OUT/${tag}_gst.out" 2> "$OUT/${tag}_gst.err" || rc=$?
	if [ "$rc" = 70 ] || [ "$rc" = 124 ] || [ "$rc" = 142 ] || [ "$rc" -ge 128 ]; then return 5; fi
	[ "$rc" = 0 ] || return 3
	cmp -s "$OUT/${tag}_ref.out" "$OUT/${tag}_gst.out" || return 4
}

run_gdir_guards() { # HOST_BIN LIB_BIN TAG
	local hbin="$1" lbin="$2" tag="$3"
	local d="$OUT/scratch_${tag}"
	make_fixtures "$d"
	local rc=0
	bound "$hbin" --libsystem "$lbin" "$OUT/g/cli_corpus" gdir_guards "$d/many" > "$OUT/${tag}_gst.out" 2> "$OUT/${tag}_gst.err" || rc=$?
	if [ "$rc" = 70 ] || [ "$rc" = 124 ] || [ "$rc" = 142 ] || [ "$rc" -ge 128 ]; then return 5; fi
	[ "$rc" = 0 ] || return 3
	grep -q '^gdir_guards=fd0:-1/9,sdup:-1/9,wrap:-1/14,bpw:-1/14$' "$OUT/${tag}_gst.out" || return 4
}

echo "== 3. D0 differential run across cores ($CORES)"
for core in $CORES; do
	export DARLING_PPC_CORE="$core" DARWIN_PPC_INTERPRETED_HITS=0
	run_corpus_pair "$HOST" "$LIB" "corpus_$core" || {
		echo "FAIL: core $core corpus diff"
		diff -u "$OUT/corpus_${core}_ref.out" "$OUT/corpus_${core}_gst.out" || true
		tail -20 "$OUT/corpus_${core}_gst.err" || true
		exit 4
	}
	grep -q '^ppcg_host: host arch=arm64 rosetta_translated=0 ' "$OUT/corpus_${core}_gst.err" || fail "$core: not native arm64"
	if [ "$core" != interpreter ]; then
		blocks="$(sed -n 's/^ppcg_host: translated_blocks=\([0-9]*\) .*/\1/p' "$OUT/corpus_${core}_gst.err")"
		[ "${blocks:-0}" -gt 0 ] 2>/dev/null || fail "$core: translated_blocks=${blocks:-none}"
	fi
	! grep -q "failed to start" "$OUT/corpus_${core}_gst.err" || fail "$core: fell back to interpreter"
	run_gdir_pair "$HOST" "$LIB" "gdir_$core" || {
		echo "FAIL: core $core gdir diff"
		diff -u "$OUT/gdir_${core}_ref.out" "$OUT/gdir_${core}_gst.out" || true
		tail -20 "$OUT/gdir_${core}_gst.err" || true
		exit 4
	}
	run_gdir_guards "$HOST" "$LIB" "gdir_guards_$core" || fail "$core: gdir_guards failed"
	echo "  ok: core $core exact D0 match (corpus + gdir + gdir_guards)"
done

first_core=""
for core in $CORES; do first_core="$core"; break; done
echo "--- corpus stdout ($first_core) ---"
if [ -n "$first_core" ] && [ -f "$OUT/corpus_${first_core}_gst.out" ]; then
	cat "$OUT/corpus_${first_core}_gst.out"
fi
echo "--- gdir stdout ($first_core) ---"
if [ -n "$first_core" ] && [ -f "$OUT/gdir_${first_core}_gst.out" ]; then
	cat "$OUT/gdir_${first_core}_gst.out"
fi

echo "== 4. mutation probes (interpreter core)"
export DARLING_PPC_CORE=interpreter DARWIN_PPC_INTERPRETED_HITS=0

mut_host() { # NAME MODE(corpus|gdir|gdir_guards) OLD NEW
	local name="$1" mode="$2" old="$3" new="$4"
	local msrc="$OUT/mut_${name}.c"
	python3 -I - "$PG/ppcg_host.c" "$msrc" "$old" "$new" <<'PY' || fail "mutation $name anchor check failed"
import sys
src, dst, old, new = sys.argv[1:]
text = open(src).read()
n = text.count(old)
if n != 1:
    print(f"anchor count={n} (expected 1)", file=sys.stderr)
    sys.exit(4)
open(dst, "w").write(text.replace(old, new, 1))
PY
	cmp -s "$PG/ppcg_host.c" "$msrc" && fail "mutation $name changed nothing"
	build_ppcg "$MLDR" "$msrc" || fail "mutation $name did not build"
	local mrc=0
	if [ "$mode" = gdir ]; then
		run_gdir_pair "$HOST" "$LIB" "mut_$name" 2>/dev/null || mrc=$?
	elif [ "$mode" = gdir_guards ]; then
		run_gdir_guards "$HOST" "$LIB" "mut_$name" 2>/dev/null || mrc=$?
	else
		run_corpus_pair "$HOST" "$LIB" "mut_$name" 2>/dev/null || mrc=$?
	fi
	[ "$mrc" = 3 ] || [ "$mrc" = 4 ] || fail "mutation $name unexpected rc=$mrc"
	echo "  ok: mutation '$name' caught (rc=$mrc)"
}

mut_lib_patch() { # NAME MUSL_REL SED_EXPR
	local name="$1" musl_rel="$2" expr="$3"
	local md="$OUT/mut_ls_$name"
	rm -rf "$md"; cp -R "$LIBSYS" "$md"
	local pcopy="$OUT/mut_musl_$name.c"
	cp "$MUSL/$musl_rel" "$pcopy"
	sed -i '' -e "$expr" "$pcopy"
	cmp -s "$MUSL/$musl_rel" "$pcopy" && fail "mutation $name changed nothing"
	diff -u "$MUSL/$musl_rel" "$pcopy" | sed "s#^--- .*#--- a/$musl_rel#; s#^+++ .*#+++ b/$musl_rel#" > "$md/libc/patches/9999-mut.patch" || true
	[ -s "$md/libc/patches/9999-mut.patch" ] || fail "mutation $name empty patch"
	build_lib "$md" "$OUT/mut_lib_$name" || fail "mutation $name did not build"
	local mrc=0
	run_corpus_pair "$HOST" "$OUT/mut_lib_$name/libSystem.B.dylib" "mut_$name" 2>/dev/null || mrc=$?
	[ "$mrc" = 3 ] || [ "$mrc" = 4 ] || fail "mutation $name unexpected rc=$mrc"
	echo "  ok: mutation '$name' caught (rc=$mrc)"
}

mut_lib_file() { # NAME REL_PATH SED_EXPR
	local name="$1" rel="$2" expr="$3"
	local md="$OUT/mut_ls_$name"
	rm -rf "$md"; cp -R "$LIBSYS" "$md"
	sed -i '' -e "$expr" "$md/$rel"
	cmp -s "$LIBSYS/$rel" "$md/$rel" && fail "mutation $name changed nothing"
	build_lib "$md" "$OUT/mut_lib_$name" || fail "mutation $name did not build"
	local mrc=0
	run_corpus_pair "$HOST" "$OUT/mut_lib_$name/libSystem.B.dylib" "mut_$name" 2>/dev/null || mrc=$?
	[ "$mrc" = 3 ] || [ "$mrc" = 4 ] || fail "mutation $name unexpected rc=$mrc"
	echo "  ok: mutation '$name' caught (rc=$mrc)"
}

mut_host gdir_dirent_reclen_noswap gdir \
	'put16(tmp + off + 16, d_reclen);' \
	'{ uint16_t r_ = d_reclen; memcpy(tmp + off + 16, &r_, 2); }'
mut_host gdir_dirent_ino_noswap gdir \
	'put64(tmp + off + 0, d_ino);' \
	'{ uint64_t i_ = d_ino; memcpy(tmp + off + 0, &i_, 8); }'
mut_host gdir_basep_no_update gdir \
	'put64(guest_ptr(a3, 8), (uint64_t)pos);' \
	'put64(guest_ptr(a3, 8), 0);'
mut_host gdir_allow_stdio_dup gdir_guards \
	$'case SYS_getdirentries64: { /* fd, buf, nbytes, 64-bit BE off_t *basep */\n\t\tif ((fd = host_fd(a0, 0)) < 0 || shares_stdio(a0)) return fail(cpu, EBADF);' \
	$'case SYS_getdirentries64: { /* fd, buf, nbytes, 64-bit BE off_t *basep */\n\t\tif ((fd = host_fd(a0, 0)) < 0) return fail(cpu, EBADF);'
build_ppcg "$MLDR" "$PG/ppcg_host.c" || fail "restore clean ppcg_host"
mut_lib_patch sscanf_drop_match src/stdio/vfscanf.c 's/if (dest) matches++;/if (0) matches++;/'
mut_lib_file getopt_drop_optopt libc/patches/0003-getopt-darwin.patch 's/+	optopt = c;/+	optopt = 0;/'

echo "ppc_cli_corpus OK"
