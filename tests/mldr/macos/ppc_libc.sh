#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# PR #70: musl-based ppc libc + 32-bit libsystem_malloc + Release -O2 C guest on Dolphin (interpreter, cached, jit)
# with D0 differential comparison against native arm64, pty TIOCGETA translation test, time zone test, and mutation probes.
# Env: OUT, MUSL, PPC_OUT, PPC_PREFIX, JOBS, CORES.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/ppc_libc}"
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
# A guest without a window cannot go through first_window.sh, so every run gets its own home and temp folder here.
GUEST_ENV=(env HOME="$OUT/guest_home" CFFIXED_USER_HOME="$OUT/guest_home" TMPDIR="$OUT/guest_tmp")
mkdir -p "$OUT/guest_home" "$OUT/guest_tmp"
bound() { "${GUEST_ENV[@]}" perl -e 'alarm 30; exec @ARGV' -- "$@"; }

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

echo "== 2. build musl-based PPC libSystem.B.dylib (-O2) and libc_test (PPC + arm64 reference)"
build_lib() { # LIBSYS_DIR HOST_DIR OUT_LIB_DIR
	local ls_dir="$1" out_l="$3"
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
build_lib "$LIBSYS" "$MLDR" "$OUT/lib"
LIB="$OUT/lib/libSystem.B.dylib"
[ -z "$("$T-nm" -u "$LIB")" ] || fail "PPC libSystem has undefined symbols: $("$T-nm" -u "$LIB")"
"$T-dyldinfo" -weak_bind "$LIB" | grep -q 'no weak binding' || fail "PPC libSystem emitted weak bindings"
"$T-dyldinfo" -lazy_bind "$LIB" | grep -q 'no compressed lazy binding info' || fail "PPC libSystem emitted lazy bindings"

# The dylib exports what libSystem_ppc.tbd lists, and no internal name even if one gets listed.
check_exports() { # LIB TBD
	local got="$1.exports" want="$1.listed" bad
	"$T-nm" -gU "$1" | awk '{print $3}' | LC_ALL=C sort > "$got"
	python3 -I "$LIBSYS/tbd_symbols.py" "$2" | LC_ALL=C sort > "$want"
	cmp -s "$got" "$want" || { echo "exports differ from $2:"; diff "$want" "$got" | head -10; return 1; }
	bad="$(grep -E '^(___|__IO_|__st_|_libsystem_|_vchroot_|_getenv_copy_np$)' "$got" |
		grep -vxE '___(cxa_atexit|cxa_finalize|divdi3|error|moddi3|progname|stack_chk_fail|stack_chk_guard|stderrp|stdinp|stdoutp|udivdi3|umoddi3)' | tr '\n' ' ')"
	[ -z "$bad" ] || { echo "internal names exported: $bad"; return 1; }
}
check_exports "$LIB" "$LIBSYS/libSystem_ppc.tbd" || fail "PPC libSystem exports"

mkdir -p "$OUT/g"
"$T-as" -arch ppc -o "$OUT/g/crt_libc.o" "$PG/crt_ppc_libc.s"
"$T-gcc" -O2 -mlong-double-64 -fPIC -fno-common -fno-stack-protector -ffreestanding -fno-builtin -nostdinc \
	-I"$LIBSYS/libc/include" -isystem "$("$T-gcc" -print-file-name=include)" \
	-c "$PG/libc_test.c" -o "$OUT/g/libc_test.o"
"$T-ld" -arch ppc -macosx_version_min 10.6 -e start -pagezero_size 0x4000 \
	-o "$OUT/g/libc_test" "$OUT/g/crt_libc.o" "$OUT/g/libc_test.o" "$LIB"
clang -arch arm64 -O2 -Wall -Wextra -Werror "$PG/libc_test.c" -o "$OUT/g/libc_test_ref"
codesign -s - -f "$OUT/g/libc_test_ref" 2>/dev/null
echo "  ok: PPC libSystem ($( "$T-nm" -gU "$LIB" | wc -l | tr -d ' ' ) exports, 0 undefined, no weak/lazy binds), libc_test built at -O2"

run_main_pair() { # HOST_BIN LIB_BIN TAG
	local hbin="$1" lbin="$2" tag="$3"
	local ref_dir="$OUT/scratch_${tag}_ref" gst_dir="$OUT/scratch_${tag}_gst"
	rm -rf "$ref_dir" "$gst_dir"; mkdir -p "$ref_dir" "$gst_dir"
	ln -sf "target-name-xyz" "$ref_dir/link"
	ln -sf "target-name-xyz" "$gst_dir/link"
	local rc=0
	PPC_LIBC_ENV_PROBE=darwin-ppc-ok bound "$OUT/g/libc_test_ref" main "$ref_dir" "$ref_dir/link" > "$OUT/${tag}_ref.out" 2> "$OUT/${tag}_ref.err" || rc=$?
	[ "$rc" = 0 ] || return 2
	rc=0
	PPC_LIBC_ENV_PROBE=darwin-ppc-ok bound "$hbin" --libsystem "$lbin" "$OUT/g/libc_test" main "$gst_dir" "$gst_dir/link" > "$OUT/${tag}_gst.out" 2> "$OUT/${tag}_gst.err" || rc=$?
	if [ "$rc" = 70 ] || [ "$rc" = 124 ] || [ "$rc" = 142 ]; then return 5; fi
	[ "$rc" = 0 ] || return 3
	cmp -s "$OUT/${tag}_ref.out" "$OUT/${tag}_gst.out" || return 4
}

run_tty_pair() { # HOST_BIN LIB_BIN TAG
	local hbin="$1" lbin="$2" tag="$3"
	"${GUEST_ENV[@]}" python3 -I - "$OUT/g/libc_test_ref" "$hbin" "$lbin" "$OUT/g/libc_test" "$OUT/${tag}_ref.out" "$OUT/${tag}_gst.out" "$OUT/${tag}_gst.err" <<'EOF'
import os, pty, subprocess, sys
ref, hbin, lbin, gst, rout, gout, gerr = sys.argv[1:]
m, s = pty.openpty()
try:
    sp = os.ttyname(s)
    r = subprocess.run([ref, "tty", sp], capture_output=True, text=True, timeout=15)
    open(rout, "w").write(r.stdout)
    if r.returncode != 0:
        sys.exit(2)
    g = subprocess.run([hbin, "--libsystem", lbin, gst, "tty", sp], capture_output=True, text=True, timeout=15)
    open(gout, "w").write(g.stdout)
    open(gerr, "w").write(g.stderr)
    if g.returncode in (70, 124, 142) or g.returncode < 0:
        sys.exit(5)
    if g.returncode != 0:
        sys.exit(3)
    if r.stdout != g.stdout:
        sys.exit(4)
finally:
    os.close(s)
    os.close(m)
EOF
}

# TZ reaches the guest through the environment; "-" runs with TZ unset. The zone files are the host's.
TZS="Europe/Berlin America/New_York Asia/Kolkata UTC Australia/Lord_Howe -"
run_tz_pair() { # HOST_BIN LIB_BIN TAG
	local hbin="$1" lbin="$2" tag="$3" z rc before after now stored
	: > "$OUT/${tag}_ref.out"; : > "$OUT/${tag}_gst.out"
	for z in $TZS; do
		local tzenv=(TZ="$z"); [ "$z" != - ] || tzenv=(-u TZ)
		echo "== TZ=$z" >> "$OUT/${tag}_ref.out"; echo "== TZ=$z" >> "$OUT/${tag}_gst.out"
		rc=0
		bound env "${tzenv[@]}" "$OUT/g/libc_test_ref" tz >> "$OUT/${tag}_ref.out" 2> "$OUT/${tag}_ref.err" || rc=$?
		[ "$rc" = 0 ] || return 2
		before="$(date +%s)"
		bound env "${tzenv[@]}" "$hbin" --libsystem "$lbin" "$OUT/g/libc_test" tz >> "$OUT/${tag}_gst.out" 2> "$OUT/${tag}_gst.err" || rc=$?
		after="$(date +%s)"
		if [ "$rc" = 70 ] || [ "$rc" = 124 ] || [ "$rc" = 142 ]; then return 5; fi
		[ "$rc" = 0 ] || return 3
		now="$(sed -n 's/^now=\([0-9-]*\) stored=.*/\1/p' "$OUT/${tag}_gst.err")"
		stored="$(sed -n 's/^now=.* stored=\([0-9-]*\)$/\1/p' "$OUT/${tag}_gst.err")"
		[ -n "$now" ] && [ "$now" = "$stored" ] && [ "$now" -ge $((before - 3)) ] && [ "$now" -le $((after + 3)) ] || return 4
	done
	cmp -s "$OUT/${tag}_ref.out" "$OUT/${tag}_gst.out" || return 4
}

echo "== 3. D0 differential run across cores ($CORES)"
for core in $CORES; do
	export DARLING_PPC_CORE="$core" DARWIN_PPC_INTERPRETED_HITS=0
	run_main_pair "$HOST" "$LIB" "main_$core" || {
		echo "FAIL: core $core main diff";
		diff -u "$OUT/main_${core}_ref.out" "$OUT/main_${core}_gst.out" || true
		tail -20 "$OUT/main_${core}_gst.err" || true
		exit 4
	}
	grep -q '^ppcg_host: host arch=arm64 rosetta_translated=0 ' "$OUT/main_${core}_gst.err" || fail "$core: not native arm64"
	if [ "$core" != interpreter ]; then
		blocks="$(sed -n 's/^ppcg_host: translated_blocks=\([0-9]*\) .*/\1/p' "$OUT/main_${core}_gst.err")"
		[ "${blocks:-0}" -gt 0 ] 2>/dev/null || fail "$core: translated_blocks=${blocks:-none}"
	fi
	! grep -q "failed to start" "$OUT/main_${core}_gst.err" || fail "$core: fell back to interpreter"
	run_tty_pair "$HOST" "$LIB" "tty_$core" || {
		echo "FAIL: core $core tty TIOCGETA diff";
		diff -u "$OUT/tty_${core}_ref.out" "$OUT/tty_${core}_gst.out" || true
		tail -20 "$OUT/tty_${core}_gst.err" || true
		exit 4
	}
	run_tz_pair "$HOST" "$LIB" "tz_$core" || {
		echo "FAIL: core $core time zone diff (rc=$?)";
		diff -u "$OUT/tz_${core}_ref.out" "$OUT/tz_${core}_gst.out" | head -40 || true
		tail -20 "$OUT/tz_${core}_gst.err" || true
		exit 4
	}
	echo "  ok: core $core exact D0 match (main + pty TIOCGETA + $(grep -c '^t=' "$OUT/tz_${core}_gst.out") localtime_r rows, time() near the host clock)"
done
echo "--- main stdout ---"
first_core=""
for core in $CORES; do first_core="$core"; break; done
if [ -n "$first_core" ] && [ -f "$OUT/main_${first_core}_gst.out" ]; then
	cat "$OUT/main_${first_core}_gst.out"
fi
echo "--- tty stdout ---"
if [ -n "$first_core" ] && [ -f "$OUT/tty_${first_core}_gst.out" ]; then
	cat "$OUT/tty_${first_core}_gst.out"
fi

echo "== 4. mutation probes (interpreter core)"
export DARLING_PPC_CORE=interpreter DARWIN_PPC_INTERPRETED_HITS=0

mut_host() { # NAME MODE(main|tty) SED_EXPR
	local name="$1" mode="$2" expr="$3"
	local msrc="$OUT/mut_${name}.c"
	cp "$PG/ppcg_host.c" "$msrc"
	sed -i '' -e "$expr" "$msrc"
	cmp -s "$PG/ppcg_host.c" "$msrc" && fail "mutation $name changed nothing"
	build_ppcg "$MLDR" "$msrc" || fail "mutation $name did not build"
	local mrc=0
	if [ "$mode" = tty ]; then
		run_tty_pair "$HOST" "$LIB" "mut_$name" 2>/dev/null || mrc=$?
	else
		run_main_pair "$HOST" "$LIB" "mut_$name" 2>/dev/null || mrc=$?
	fi
	[ "$mrc" = 4 ] || fail "mutation $name not caught by a wrong value (rc=$mrc; 3 is a failed run)"
	echo "  ok: mutation '$name' caught (rc=$mrc)"
}

mut_lib() { # NAME REL_PATH SED_EXPR [RUNNER]
	local name="$1" rel="$2" expr="$3" run="${4:-run_main_pair}"
	local md="$OUT/mut_ls_$name"
	rm -rf "$md"; cp -R "$LIBSYS" "$md"
	sed -i '' -e "$expr" "$md/$rel"
	cmp -s "$LIBSYS/$rel" "$md/$rel" && fail "mutation $name changed nothing"
	build_lib "$md" "$MLDR" "$OUT/mut_lib_$name" || fail "mutation $name did not build"
	local mrc=0
	"$run" "$HOST" "$OUT/mut_lib_$name/libSystem.B.dylib" "mut_$name" 2>/dev/null || mrc=$?
	[ "$mrc" = 4 ] || fail "mutation $name not caught by a wrong value (rc=$mrc; 3 is a failed run)"
	echo "  ok: mutation '$name' caught (rc=$mrc)"
}

mut_host tiocgeta_speed_endian tty 's/put32(b + 40, (uint32_t)t.c_ospeed);/{ uint32_t s_ = (uint32_t)t.c_ospeed; memcpy(b + 40, \&s_, 4); }/'
mut_host getentropy_allow_257 main 's/if (a1 > 256) return fail(cpu, EINVAL);/if (a1 > 256) return succeed(cpu, 0);/'
mut_host iovec_no_swap main 's/uint32_t len = be32(p + (size_t)k \* 8 + 4);/uint32_t len; memcpy(\&len, p + (size_t)k * 8 + 4, 4);/'
# restore clean ppcg_host before lib mutants
build_ppcg "$MLDR" "$PG/ppcg_host.c" || fail "restore clean ppcg_host"
mut_lib setjmp_drop_r14 libc/glue/setjmp_ppc.s '/stw r14, 16(r3)/d'
mut_lib malloc_8byte_hdr libsystem_malloc.c 's/struct blk { size_t size, state, pad\[2\]; };/struct blk { size_t size, state; };/;/_Static_assert/d'
mut_lib tm_field_offset libc/include/time.h 's/tm_yday, tm_isdst;/tm_isdst, tm_yday;/' run_tz_pair
mut_lib tz_ignored libc/glue/tz.c 's/const char \*v = getenv(name);/const char *v = 0;/' run_tz_pair
mut_lib time_pointer_unwritten libc/glue/time.c 's/if (out) \*out = s;/(void)out;/' run_tz_pair
mut_lib difftime_swapped libc/glue/tz.c 's/(double)t1 - (double)t0/(double)t0 - (double)t1/' run_tz_pair
mut_lib localtime_is_utc libc/glue/tz.c 's/return localtime_r(t, \&local_tm);/return __ls_tz_gmtime_r(t, \&local_tm);/' run_tz_pair
mut_lib one_static_tm libc/glue/tz.c 's/gmtime_r(t, \&utc_tm);/gmtime_r(t, \&local_tm);/' run_tz_pair

mut_export() { # NAME NAME_TO_LIST: a listed internal name must be refused
	local md="$OUT/mut_ls_$1"
	rm -rf "$md"; cp -R "$LIBSYS" "$md"
	sed -i '' -e "s/symbols:         \[ /&$2, /" "$md/libSystem_ppc.tbd"
	build_lib "$md" "$MLDR" "$OUT/mut_lib_$1" || fail "mutation $1 did not build"
	"$T-nm" -gU "$OUT/mut_lib_$1/libSystem.B.dylib" | grep -q " $2\$" || fail "mutation $1 changed nothing"
	! check_exports "$OUT/mut_lib_$1/libSystem.B.dylib" "$md/libSystem_ppc.tbd" > /dev/null || fail "mutation $1 not caught"
	echo "  ok: mutation '$1' caught (export check)"
}
mut_export internal_name_exported ___tz_init

echo "ppc_libc OK"
