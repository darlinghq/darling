#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Multi-dylib PPC loader harness: verifies repeatable --dylib GUEST_PATH=HOST_PATH,
# cross-dylib binding (exe -> libdmath, exe -> libSystem, libdmath -> libSystem),
# non-overlapping 16 MiB slide spacing (incl. >16 MiB dylib), Release -O2 D0 parity
# vs native arm64 across all 3 Dolphin cores (interpreter, cached, jit), negative
# CLI/loader checks (incl. cycles, stack overlap, >MACHO_NAME_MAX), and mutation probes.
# Compatible with /bin/bash 3.2.57. Env: OUT, MUSL, PPC_OUT, PPC_PREFIX, JOBS, CORES.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/ppc_multidylib}"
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
		rm -rf "$OUT/mut_"* "$OUT/scratch_"* "$OUT/ppc/dolphin-ppc.stage."* 2>/dev/null || true
	fi
}
trap cleanup EXIT
fail() { echo "FAIL: $*"; exit 4; }
bound() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }
ppc_cc() {
	"$T-gcc" -O2 -mlong-double-64 -fPIC -fno-common -fno-stack-protector -ffreestanding -fno-builtin -nostdinc \
		-I"$LIBSYS/libc/include" -isystem "$("$T-gcc" -print-file-name=include)" "$@"
}

echo "== 1. build ppcg_host (copying cached dolphin-ppc atomically under lock)"
LOCAL_PPC="$OUT/ppc"
mkdir -p "$LOCAL_PPC"
if [ ! -f "$LOCAL_PPC/dolphin-ppc/.darwin-patched" ]; then
	[ ! -e "$LOCAL_PPC/dolphin-ppc" ] || fail "partial $LOCAL_PPC/dolphin-ppc exists without .darwin-patched"
	if [ -f "$PPC_OUT/dolphin-ppc/.darwin-patched" ]; then
		stage="$LOCAL_PPC/dolphin-ppc.stage.$$"
		lockf -t 1200 "$LOCK_DIR/darling-ppc-build.lock" cp -R "$PPC_OUT/dolphin-ppc" "$stage"
		mv "$stage" "$LOCAL_PPC/dolphin-ppc"
	fi
fi
build_ppcg() { # MLDR_DIR HOST_SRC
	lockf -t 1200 "$LOCK_DIR/darling-ppc-build.lock" env BUILD_ONLY=1 OUT="$LOCAL_PPC" PPC_EXTRA_TARGETS=ppcg_host \
		PPCG_HOST_SRC="$2" PPCG_MLDR_DIR="$1" JOBS="${JOBS:-4}" \
		"$REPO/src/startup/mldr/emu/ppc/macos/run.sh" > "$OUT/host.log" 2>&1 || { tail -30 "$OUT/host.log"; return 1; }
}
build_ppcg "$MLDR" "$PG/ppcg_host.c"
HOST="$LOCAL_PPC/build/ppcg_host"

echo "== 2. build PPC libSystem, libdmath, libdtag, libdhuge, cycle/overlap fixtures (-O2) and arm64 ref"
mkdir -p "$OUT/lib" "$OUT/g"
ARCH=ppc PPC_PREFIX="$PPC_PREFIX" JOBS="${JOBS:-4}" /bin/bash "$LIBSYS/libc/build_libc.sh" "$MUSL" "$OUT/lib" > "$OUT/libc.log" 2>&1 || { tail -30 "$OUT/libc.log"; exit 1; }
"$T-gcc" -O2 -mlong-double-64 -fPIC -fno-common -fno-stack-protector -ffreestanding -fno-builtin \
	-c "$LIBSYS/libsystem_malloc.c" -o "$OUT/lib/libsystem_malloc.o"
"$T-gcc" -O2 -mlong-double-64 -fPIC -fno-common -fno-stack-protector -ffreestanding -fno-builtin \
	-c "$LIBSYS/libsystem_st.c" -o "$OUT/lib/libsystem_st.o"
"$T-as" -arch ppc -o "$OUT/lib/libsystem_ppc.o" "$PG/libsystem_ppc.s"
"$T-as" -arch ppc -o "$OUT/lib/setjmp_ppc.o" "$LIBSYS/libc/glue/setjmp_ppc.s"
python3 -I "$LIBSYS/tbd_symbols.py" "$LIBSYS/libSystem_ppc.tbd" > "$OUT/lib/exports.txt"
"$T-ld" -arch ppc -dylib -macosx_version_min 10.6 -install_name /usr/lib/libSystem.B.dylib -exported_symbols_list "$OUT/lib/exports.txt" \
	-o "$OUT/lib/libSystem.B.dylib" "$OUT/lib/libsystem_ppc.o" "$OUT/lib/libsystem_malloc.o" "$OUT/lib/libsystem_st.o" "$OUT/lib/setjmp_ppc.o" $(cat "$OUT/lib/libc/gen/objs.txt")
LIB="$OUT/lib/libSystem.B.dylib"
LIB_UNDEF="$("$T-nm" -u "$LIB")" || fail "nm failed on libSystem"
[ -z "$LIB_UNDEF" ] || fail "PPC libSystem has undefined symbols"

# Reuse private GPR millicode helpers from setjmp_ppc.s (not exported by libSystem.B.dylib).
{ printf '\t.text\n'; sed -n '/^; GCC out-of-line GPR/,$p' "$LIBSYS/libc/glue/setjmp_ppc.s"; } > "$OUT/lib/gpr_priv.s"
"$T-as" -arch ppc -o "$OUT/lib/gpr_priv.o" "$OUT/lib/gpr_priv.s"
ppc_cc -c "$PG/libdmath.c" -o "$OUT/lib/libdmath.o"
"$T-ld" -arch ppc -dylib -macosx_version_min 10.6 -install_name /usr/lib/libdmath.dylib \
	-o "$OUT/lib/libdmath.dylib" "$OUT/lib/libdmath.o" "$OUT/lib/gpr_priv.o" "$LIB"
DMATH="$OUT/lib/libdmath.dylib"
DMATH_EXPORTS="$("$T-nm" -gU "$DMATH")" || fail "nm failed on libdmath"
if printf '%s\n' "$DMATH_EXPORTS" | grep -qE '(^| )(saveGPR|restGPR|restGPRx)$'; then
	fail "libdmath exported private GPR helpers"
fi
"$T-dyldinfo" -weak_bind "$DMATH" | grep -q 'no weak binding' || fail "libdmath emitted weak bindings"
"$T-dyldinfo" -lazy_bind "$DMATH" | grep -q 'no compressed lazy binding info' || fail "libdmath emitted lazy bindings"
DMATH_DEPS="$("$T-dyldinfo" -bind "$DMATH" 2>&1 | awk 'NR>2 && NF>=7 {print $6}' | sort -u | tr '\n' ' ')"
[ "$DMATH_DEPS" = "libSystem " ] || fail "libdmath unexpected bind deps: '$DMATH_DEPS'"

# Tiny 3rd dylib (proves <1 GiB stepping), >16 MiB dylib (proves multi-step span), and stack-overlap dylib.
printf '#include <stdint.h>\nuint32_t dtag_value(void) { return 0x20260760u; }\n' > "$OUT/lib/libdtag.c"
ppc_cc -c "$OUT/lib/libdtag.c" -o "$OUT/lib/libdtag.o"
"$T-ld" -arch ppc -dylib -macosx_version_min 10.6 -install_name /usr/lib/libdtag.dylib -o "$OUT/lib/libdtag.dylib" "$OUT/lib/libdtag.o"
DTAG="$OUT/lib/libdtag.dylib"

printf '.zerofill __DATA,__bss,_huge_pad,0x01400000,12\n' > "$OUT/lib/huge_pad.s"
"$T-as" -arch ppc -o "$OUT/lib/huge_pad.o" "$OUT/lib/huge_pad.s"
printf '#include <stdint.h>\nuint32_t dhuge_value(void) { return 0x16000020u; }\n' > "$OUT/lib/libdhuge.c"
ppc_cc -c "$OUT/lib/libdhuge.c" -o "$OUT/lib/libdhuge.o"
"$T-ld" -arch ppc -dylib -macosx_version_min 10.6 -install_name /usr/lib/libdhuge.dylib -o "$OUT/lib/libdhuge.dylib" "$OUT/lib/libdhuge.o" "$OUT/lib/huge_pad.o"
DHUGE="$OUT/lib/libdhuge.dylib"

printf '.zerofill __DATA,__bss,_ov_pad,0x70000000,12\n' > "$OUT/lib/ov_pad.s"
"$T-as" -arch ppc -o "$OUT/lib/ov_pad.o" "$OUT/lib/ov_pad.s"
"$T-ld" -arch ppc -dylib -macosx_version_min 10.6 -install_name /usr/lib/libdtag.dylib -o "$OUT/lib/libstackov.dylib" "$OUT/lib/libdtag.o" "$OUT/lib/ov_pad.o"
STACKOV="$OUT/lib/libstackov.dylib"

# Cycle fixtures: self-cycle (libcycs -> libcycs) and mutual cycle (libcyca -> libcycb -> libcyca).
printf '#include <stdint.h>\nextern uint32_t cycb_fn(void);\nstatic uint32_t (*volatile p)(void) = cycb_fn;\nuint32_t cyca_fn(void) { return p ? p() : 1u; }\n' > "$OUT/lib/libcyca.c"
printf '#include <stdint.h>\nextern uint32_t cyca_fn(void);\nstatic uint32_t (*volatile p)(void) = cyca_fn;\nuint32_t cycb_fn(void) { return p ? p() : 2u; }\n' > "$OUT/lib/libcycb.c"
printf '#include <stdint.h>\nuint32_t cycb_fn(void) { return 2u; }\n' > "$OUT/lib/libcycb_stub.c"
ppc_cc -c "$OUT/lib/libcyca.c" -o "$OUT/lib/libcyca.o"
ppc_cc -c "$OUT/lib/libcycb.c" -o "$OUT/lib/libcycb.o"
ppc_cc -c "$OUT/lib/libcycb_stub.c" -o "$OUT/lib/libcycb_stub.o"
"$T-ld" -arch ppc -dylib -macosx_version_min 10.6 -install_name /usr/lib/libcycb.dylib -o "$OUT/lib/libcycb_stub.dylib" "$OUT/lib/libcycb_stub.o"
"$T-ld" -arch ppc -dylib -macosx_version_min 10.6 -install_name /usr/lib/libcyca.dylib -o "$OUT/lib/libcyca.dylib" "$OUT/lib/libcyca.o" "$OUT/lib/libcycb_stub.dylib"
"$T-ld" -arch ppc -dylib -macosx_version_min 10.6 -install_name /usr/lib/libcycb.dylib -o "$OUT/lib/libcycb.dylib" "$OUT/lib/libcycb.o" "$OUT/lib/libcyca.dylib"
python3 -I - "$OUT/lib/libcyca.dylib" "$OUT/lib/libcycs.dylib" <<'PY'
import sys
src, dst = sys.argv[1:]
data = open(src, "rb").read()
a, b = b"/usr/lib/libcyca.dylib\0", b"/usr/lib/libcycb.dylib\0"
assert len(a) == len(b) and data.count(a) == 1 and data.count(b) == 1
open(dst, "wb").write(data.replace(b, a, 1))
PY

"$T-as" -arch ppc -o "$OUT/g/crt_libc.o" "$PG/crt_ppc_libc.s"
ppc_cc -c "$PG/multidylib_test.c" -o "$OUT/g/multidylib_test.o"
"$T-ld" -arch ppc -macosx_version_min 10.6 -e start -pagezero_size 0x4000 \
	-o "$OUT/g/multidylib_test" "$OUT/g/crt_libc.o" "$OUT/g/multidylib_test.o" "$LIB" "$DMATH"

cat > "$OUT/g/three_test.c" <<'EOF'
#include <stdint.h>
#include <stdio.h>
extern uint32_t dmath_get_ops(void);
extern uint32_t dtag_value(void);
static __typeof__(printf) *volatile printf_imp = printf;
static __typeof__(dmath_get_ops) *volatile dmath_get_ops_imp = dmath_get_ops;
static __typeof__(dtag_value) *volatile dtag_value_imp = dtag_value;
int main(void) { printf_imp("three=%08x,%u\n", dtag_value_imp(), dmath_get_ops_imp()); return 0; }
EOF
ppc_cc -c "$OUT/g/three_test.c" -o "$OUT/g/three_test.o"
"$T-ld" -arch ppc -macosx_version_min 10.6 -e start -pagezero_size 0x4000 \
	-o "$OUT/g/three_test" "$OUT/g/crt_libc.o" "$OUT/g/three_test.o" "$LIB" "$DMATH" "$DTAG"

cat > "$OUT/g/huge_test.c" <<'EOF'
#include <stdint.h>
#include <stdio.h>
extern uint32_t dhuge_value(void);
extern uint32_t dtag_value(void);
static __typeof__(printf) *volatile printf_imp = printf;
static __typeof__(dhuge_value) *volatile dhuge_value_imp = dhuge_value;
static __typeof__(dtag_value) *volatile dtag_value_imp = dtag_value;
int main(void) { printf_imp("huge=%08x,%08x\n", dhuge_value_imp(), dtag_value_imp()); return 0; }
EOF
ppc_cc -c "$OUT/g/huge_test.c" -o "$OUT/g/huge_test.o"
"$T-ld" -arch ppc -macosx_version_min 10.6 -e start -pagezero_size 0x4000 \
	-o "$OUT/g/huge_test" "$OUT/g/crt_libc.o" "$OUT/g/huge_test.o" "$LIB" "$DHUGE" "$DTAG"

cat > "$OUT/g/cyc_exe.c" <<'EOF'
#include <stdint.h>
extern uint32_t cyca_fn(void);
static __typeof__(cyca_fn) *volatile cyca_fn_imp = cyca_fn;
int main(void) { return (int)cyca_fn_imp(); }
EOF
ppc_cc -c "$OUT/g/cyc_exe.c" -o "$OUT/g/cyc_exe.o"
"$T-ld" -arch ppc -macosx_version_min 10.6 -e start -pagezero_size 0x4000 \
	-o "$OUT/g/cyc_exe" "$OUT/g/crt_libc.o" "$OUT/g/cyc_exe.o" "$LIB" "$OUT/lib/libcyca.dylib"

python3 -I - "$OUT/g/multidylib_test" "$OUT/g/bad_sym" <<'PY'
import sys
src, dst = sys.argv[1:]
data = open(src, "rb").read()
target = b"_dmath_get_ops\0"
assert data.count(target) >= 1, "missing _dmath_get_ops symbol"
open(dst, "wb").write(data.replace(target, b"_dmath_no_such\0", 1))
PY

clang -arch arm64 -O2 -Wall -Wextra -Werror "$PG/libdmath.c" "$PG/multidylib_test.c" -o "$OUT/g/multidylib_test_ref"
codesign -s - -f "$OUT/g/multidylib_test_ref" 2>/dev/null
echo "  ok: libdmath ($(printf '%s\n' "$DMATH_EXPORTS" | wc -l | tr -d ' ') exports), libdtag, libdhuge, cycle/overlap fixtures built at -O2"

check_spans() { # ERR_FILE EXPECT_COUNT [MIN_STEP_LABEL_A MIN_STEP_LABEL_B MIN_STEP_HEX]
	python3 -I - "$@" <<'PY' || return 4
import re, sys
err_path, want = sys.argv[1], int(sys.argv[2])
text = open(err_path).read()
spans = [(n, int(a, 16), int(b, 16)) for n, a, b in re.findall(r'^ppcg_host: span (\S+) (0x[0-9a-f]+) (0x[0-9a-f]+)$', text, re.M)]
assert len(spans) == want, f"expected {want} spans, got {spans}"
by_name = {}
for i in range(len(spans)):
    ni, li, hi = spans[i]
    by_name[ni] = (li, hi)
    assert li < hi, f"bad span {spans[i]}"
    if ni != "exe":
        assert 0x80000000 <= li and hi <= 0xeff00000, f"dylib span out of range: {spans[i]}"
    for j in range(i + 1, len(spans)):
        nj, lj, hj = spans[j]
        assert not (li < hj and lj < hi), f"overlapping spans: {spans[i]} and {spans[j]}"
if len(sys.argv) == 6:
    la, lb, min_step = sys.argv[3], sys.argv[4], int(sys.argv[5], 16)
    assert by_name[lb][0] - by_name[la][0] >= min_step, f"expected {lb}-{la} >= {hex(min_step)}, got {by_name}"
PY
}

check_core_err() { # ERR_FILE CORE
	local err="$1" core="$2"
	grep -q '^ppcg_host: host arch=arm64 rosetta_translated=0 ' "$err" || fail "$core ($err): not native arm64"
	if [ "$core" != interpreter ]; then
		local blocks
		blocks="$(sed -n 's/^ppcg_host: translated_blocks=\([0-9]*\) .*/\1/p' "$err")"
		[ "${blocks:-0}" -gt 0 ] 2>/dev/null || fail "$core ($err): translated_blocks=${blocks:-none}"
	fi
	! grep -q "failed to start" "$err" || fail "$core ($err): fell back to interpreter"
}

run_pair() { # HOST_BIN LIB_BIN DMATH_BIN TAG [USE_DYLIB_FOR_LIBSYS]
	local hbin="$1" lbin="$2" dbin="$3" tag="$4" use_dy="${5:-0}"
	local rc=0
	bound "$OUT/g/multidylib_test_ref" > "$OUT/${tag}_ref.out" 2> "$OUT/${tag}_ref.err" || rc=$?
	[ "$rc" = 0 ] || return 2
	rc=0
	if [ "$use_dy" = 1 ]; then
		bound "$hbin" --dylib "/usr/lib/libSystem.B.dylib=$lbin" --dylib "/usr/lib/libdmath.dylib=$dbin" \
			"$OUT/g/multidylib_test" > "$OUT/${tag}_gst.out" 2> "$OUT/${tag}_gst.err" || rc=$?
	else
		bound "$hbin" --libsystem "$lbin" --dylib "/usr/lib/libdmath.dylib=$dbin" \
			"$OUT/g/multidylib_test" > "$OUT/${tag}_gst.out" 2> "$OUT/${tag}_gst.err" || rc=$?
	fi
	if [ "$rc" = 70 ] || [ "$rc" = 124 ] || [ "$rc" = 142 ] || [ "$rc" -ge 128 ]; then return 5; fi
	[ "$rc" = 0 ] || return 3
	cmp -s "$OUT/${tag}_ref.out" "$OUT/${tag}_gst.out" || return 4
}

echo "== 3. D0 differential run across cores ($CORES)"
for core in $CORES; do
	export DARLING_PPC_CORE="$core" DARWIN_PPC_INTERPRETED_HITS=0
	run_pair "$HOST" "$LIB" "$DMATH" "multi_$core" 0 || {
		echo "FAIL: core $core multidylib diff"
		diff -u "$OUT/multi_${core}_ref.out" "$OUT/multi_${core}_gst.out" || true
		tail -20 "$OUT/multi_${core}_gst.err" || true
		exit 4
	}
	check_core_err "$OUT/multi_${core}_gst.err" "$core"
	check_spans "$OUT/multi_${core}_gst.err" 3 || fail "$core: invalid or overlapping spans"
	run_pair "$HOST" "$LIB" "$DMATH" "multi_dy_$core" 1 || fail "$core: pure --dylib mode failed"
	rc=0
	bound "$HOST" --libsystem "$LIB" --dylib "/usr/lib/libdmath.dylib=$DMATH" --dylib "/usr/lib/libdtag.dylib=$DTAG" \
		"$OUT/g/three_test" > "$OUT/three_${core}.out" 2> "$OUT/three_${core}.err" || rc=$?
	[ "$rc" = 0 ] || fail "$core: 3-dylib run rc=$rc"
	grep -q '^three=20260760,0$' "$OUT/three_${core}.out" || fail "$core: 3-dylib stdout mismatch"
	check_core_err "$OUT/three_${core}.err" "$core"
	check_spans "$OUT/three_${core}.err" 4 || fail "$core: 3-dylib spans invalid"
	rc=0
	bound "$HOST" --libsystem "$LIB" --dylib "/usr/lib/libdhuge.dylib=$DHUGE" --dylib "/usr/lib/libdtag.dylib=$DTAG" \
		"$OUT/g/huge_test" > "$OUT/huge_${core}.out" 2> "$OUT/huge_${core}.err" || rc=$?
	[ "$rc" = 0 ] || fail "$core: huge dylib run rc=$rc"
	grep -q '^huge=16000020,20260760$' "$OUT/huge_${core}.out" || fail "$core: huge dylib stdout mismatch"
	check_core_err "$OUT/huge_${core}.err" "$core"
	check_spans "$OUT/huge_${core}.err" 4 /usr/lib/libdhuge.dylib /usr/lib/libdtag.dylib 0x02000000 || fail "$core: huge dylib spans invalid"
	echo "  ok: core $core exact D0 match (2-dylib + pure --dylib + 3-dylib + >16 MiB dylib)"
done

first_core=""
for core in $CORES; do first_core="$core"; break; done
echo "--- multidylib stdout ($first_core) ---"
if [ -n "$first_core" ] && [ -f "$OUT/multi_${first_core}_gst.out" ]; then
	cat "$OUT/multi_${first_core}_gst.out"
fi

echo "== 4. negative CLI and loader checks"
export DARLING_PPC_CORE=interpreter DARWIN_PPC_INTERPRETED_HITS=0
neg() { # NAME SUBSTR ARGS...
	local name="$1" want="$2"; shift 2
	local rc=0
	bound "$HOST" "$@" > "$OUT/neg.out" 2> "$OUT/neg.err" < /dev/null || rc=$?
	if [ "$rc" != 70 ] || [ -s "$OUT/neg.out" ] || ! grep -qF -- "$want" "$OUT/neg.err"; then
		fail "neg '$name': rc=$rc stderr=$(tail -2 "$OUT/neg.err")"
	fi
	echo "  ok: neg '$name'"
}
LONG_GUEST="/usr/lib/$(printf '%0120d' 0 | tr 0 a).dylib"
neg "missing =" "expects GUEST_PATH=HOST_PATH" --libsystem "$LIB" --dylib "/usr/lib/libdmath.dylib" "$OUT/g/multidylib_test"
neg "empty guest path" "guest path must be 1 to" --libsystem "$LIB" --dylib "=$DMATH" "$OUT/g/multidylib_test"
neg "guest path too long" "guest path must be 1 to 127 bytes" --libsystem "$LIB" --dylib "$LONG_GUEST=$DMATH" "$OUT/g/multidylib_test"
neg "empty host path" "host path must not be empty" --libsystem "$LIB" --dylib "/usr/lib/libdmath.dylib=" "$OUT/g/multidylib_test"
neg "non-absolute guest path" "guest path must be absolute" --libsystem "$LIB" --dylib "libdmath.dylib=$DMATH" "$OUT/g/multidylib_test"
neg "unreadable host path" "cannot open --dylib" --libsystem "$LIB" --dylib "/usr/lib/libdmath.dylib=$OUT/lib/no_such.dylib" "$OUT/g/multidylib_test"
neg "duplicate --dylib" "duplicate --dylib mapping" --libsystem "$LIB" --dylib "/usr/lib/libdmath.dylib=$DMATH" --dylib "/usr/lib/libdmath.dylib=$DMATH" "$OUT/g/multidylib_test"
neg "duplicate with --libsystem" "duplicate --dylib mapping for /usr/lib/libSystem.B.dylib" --libsystem "$LIB" --dylib "/usr/lib/libSystem.B.dylib=$LIB" "$OUT/g/multidylib_test"
neg "duplicate --libsystem" "duplicate --dylib mapping for /usr/lib/libSystem.B.dylib" --libsystem "$LIB" --libsystem "$LIB" "$OUT/g/multidylib_test"
neg "too many --dylib" "too many --dylib mappings" \
	--libsystem "$LIB" \
	--dylib "/usr/lib/l1.dylib=$DMATH" --dylib "/usr/lib/l2.dylib=$DMATH" \
	--dylib "/usr/lib/l3.dylib=$DMATH" --dylib "/usr/lib/l4.dylib=$DMATH" \
	--dylib "/usr/lib/l5.dylib=$DMATH" --dylib "/usr/lib/l6.dylib=$DMATH" \
	--dylib "/usr/lib/l7.dylib=$DMATH" --dylib "/usr/lib/l8.dylib=$DMATH" \
	"$OUT/g/multidylib_test"
neg "missing --dylib for LC_LOAD_DYLIB" "no mapping for dependency /usr/lib/libdmath.dylib" --libsystem "$LIB" "$OUT/g/multidylib_test"
neg "wrong install name" "bind ordinal names a dylib that is not loaded" --libsystem "$LIB" --dylib "/usr/lib/libdmath.dylib=$DTAG" "$OUT/g/multidylib_test"
neg "unresolved export" "bind symbol not found" --libsystem "$LIB" --dylib "/usr/lib/libdmath.dylib=$DMATH" "$OUT/g/bad_sym"
neg "self cyclic dependency" "cyclic dependency /usr/lib/libcyca.dylib" --libsystem "$LIB" --dylib "/usr/lib/libcyca.dylib=$OUT/lib/libcycs.dylib" "$OUT/g/cyc_exe"
neg "mutual cyclic dependency" "cyclic dependency /usr/lib/libcyca.dylib" --libsystem "$LIB" --dylib "/usr/lib/libcyca.dylib=$OUT/lib/libcyca.dylib" --dylib "/usr/lib/libcycb.dylib=$OUT/lib/libcycb.dylib" "$OUT/g/cyc_exe"
neg "dylib overlaps guest stack" "overlaps guest stack" --libsystem "$LIB" --dylib "/usr/lib/libdmath.dylib=$DMATH" --dylib "/usr/lib/libdtag.dylib=$STACKOV" "$OUT/g/three_test"

echo "== 5. mutation probes (interpreter core)"
mut_host() { # NAME WANT_SUBSTR OLD NEW ARGS...
	local name="$1" want="$2" old="$3" new="$4"; shift 4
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
	bound "$HOST" "$@" > "$OUT/mut_${name}.out" 2> "$OUT/mut_${name}.err" || mrc=$?
	if [ "$mrc" = 70 ] && grep -qF -- "$want" "$OUT/mut_${name}.err"; then fail "mutation $name survived"; fi
	if [ "$mrc" -ge 128 ] || [ "$mrc" = 124 ] || [ "$mrc" = 142 ]; then fail "mutation $name crashed rc=$mrc"; fi
	echo "  ok: mutation '$name' caught (rc=$mrc)"
}

mut_host dylib_allow_dup "duplicate --dylib mapping" \
	'if (strcmp(g_dylibs[j].guest, guest) == 0) die("duplicate --dylib mapping for %s", guest);' \
	'if (0) die("duplicate --dylib mapping for %s", guest);' \
	--libsystem "$LIB" --dylib "/usr/lib/libdmath.dylib=$DMATH" --dylib "/usr/lib/libdmath.dylib=$DMATH" "$OUT/g/multidylib_test"
mut_host dylib_allow_relative "guest path must be absolute" \
	"if (!guest[0] || guest[0] != '/') die(\"%s guest path must be absolute: '%s'\", opt, guest);" \
	"if (!guest[0]) die(\"%s guest path must be absolute: '%s'\", opt, guest);" \
	--libsystem "$LIB" --dylib "libdmath.dylib=$DMATH" "$OUT/g/multidylib_test"
mut_host dylib_allow_missing_eq "expects GUEST_PATH=HOST_PATH" \
	"if (!eq) die(\"--dylib expects GUEST_PATH=HOST_PATH, got '%s'\", spec);" \
	"if (!eq) return;" \
	--libsystem "$LIB" --dylib "/usr/lib/libdmath.dylib" "$OUT/g/multidylib_test"
mut_host dylib_allow_missing_dep "no mapping for dependency /usr/lib/libdmath.dylib" \
	'if (strcmp(dep, "/usr/lib/libSystem.B.dylib") != 0 || !g_libsystem) die("no mapping for dependency %s", dep);' \
	'' \
	--libsystem "$LIB" "$OUT/g/multidylib_test"

# Restore clean ppcg_host.c before testing a macho_map.c mutant.
build_ppcg "$MLDR" "$PG/ppcg_host.c" || fail "restore clean ppcg_host"
mm_dir="$OUT/mut_mldr"
rm -rf "$mm_dir"; cp -R "$MLDR" "$mm_dir"
python3 -I - "$MLDR/macho_map.c" "$mm_dir/macho_map.c" <<'PY' || fail "mutation ppc_1gib_step anchor check failed"
import sys
src, dst = sys.argv[1:]
text = open(src).read()
old = "if (arch->guest_hi <= 0x100000000ull) {"
assert text.count(old) == 1, f"anchor count={text.count(old)}"
open(dst, "w").write(text.replace(old, "if (0) {", 1))
PY
build_ppcg "$mm_dir" "$PG/ppcg_host.c" || fail "mutation ppc_1gib_step did not build"
mrc=0
bound "$HOST" --libsystem "$LIB" --dylib "/usr/lib/libdmath.dylib=$DMATH" --dylib "/usr/lib/libdtag.dylib=$DTAG" \
	"$OUT/g/three_test" > "$OUT/mut_step.out" 2> "$OUT/mut_step.err" || mrc=$?
[ "$mrc" = 70 ] && grep -qF "segment outside guest window" "$OUT/mut_step.err" || fail "mutation ppc_1gib_step unexpected rc=$mrc"
echo "  ok: mutation 'ppc_1gib_step' caught (rc=$mrc)"
build_ppcg "$MLDR" "$PG/ppcg_host.c" || fail "restore clean ppcg_host"

echo "ppc_multidylib OK"
