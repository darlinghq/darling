#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Multi-dylib i386 loader harness under FEX (arm64 host): verifies repeatable
# --dylib GUEST_PATH=HOST_PATH, cross-dylib binding (exe -> libdmath, exe -> libSystem,
# libdmath -> libSystem), non-overlapping 16 MiB slide spacing (incl. >16 MiB dylib),
# dependency-order __mod_init_func execution, Release -O2 D0 parity vs native arm64,
# negative CLI/loader checks (incl. cycles, stack overlap, >MACHO_NAME_MAX), and
# mutation probes. Compatible with /bin/bash 3.2.57. Env: OUT, MUSL, FEX_OUT, LD64, JOBS.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/i386_multidylib}"
MUSL="${MUSL:-$REPO/build-macos/musl}"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
LD64="${LD64:-$REPO/build-macos/toolchain/prefix/bin/powerpc-apple-darwin8-ld}"
DYLDINFO="${DYLDINFO:-$(dirname "$LD64")/powerpc-apple-darwin8-dyldinfo}"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
MLDR="$REPO/src/startup/mldr/macos"
LIBSYS="$REPO/src/startup/mldr/macos/libsystem"
IG="$HERE/i386guest"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
for t in ninja python3 perl clang c++ nm; do command -v "$t" >/dev/null || { echo "FAIL: $t not found"; exit 2; }; done
[ -x "$LD64" ] || { echo "FAIL: no cctools-port ld64 at $LD64"; exit 2; }
[ -x "$DYLDINFO" ] || { echo "FAIL: no cctools-port dyldinfo at $DYLDINFO"; exit 2; }
[ -d "$MUSL/src" ] || { echo "FAIL: MUSL=$MUSL missing"; exit 2; }
export LD64 MUSL

mkdir -p "$OUT/host" "$OUT/lib" "$OUT/g"
cleanup() {
	local rc=$?
	if [ "$rc" = 0 ] && [ -n "${OUT:-}" ] && [ -d "$OUT" ]; then
		rm -rf "$OUT/mut_"* 2>/dev/null || true
	fi
}
trap cleanup EXIT
fail() { echo "FAIL: $*"; exit 4; }
bound() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }

I386_INC="$(clang -target i386-apple-macos10.6 -print-file-name=include)"
i386_cc() {
	clang -target i386-apple-macos10.6 -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin \
		-fno-stack-protector -fPIC -nostdinc -I"$LIBSYS/libc/include" -isystem "$I386_INC" "$@"
}

echo "== 1. build fex_host (reading cached FEX_OUT read-only, isolated HOST_OUT)"
B="$FEX_OUT/build"
if [ ! -f "$B/FEXCore/Source/libFEXCore.a" ]; then
	env BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$OUT/host" MLDR_DIR="$MLDR" JOBS="${JOBS:-4}" \
		"$FEX_DIR/run.sh" > "$OUT/host.log" 2>&1 || { tail -30 "$OUT/host.log"; exit 1; }
fi
FLAGS="$(ninja -C "$B" -t commands FEXCore | grep 'Interface/Core/Core.cpp$' | sed -e 's|^[^ ]* ||' -e 's| -MD .*||' || true)"
[ -n "$FLAGS" ] || fail "cannot read FEXCore compile flags from $B"
LIBS="$(find "$B" -name '*.a' ! -name 'libJemallocLibs.a' | sort | tr '\n' ' ')"
build_mldr() { # MLDR_DIR
	local mdir="$1" f
	for f in macho_map gmem binder; do
		clang -arch arm64 -O2 -Wall -Wextra -Werror -fno-builtin -fno-stack-protector -ffreestanding \
			-I"$mdir" -I"$REPO/src/startup/mldr" -c "$mdir/$f.c" -o "$OUT/host/$f.o"
	done
	clang -arch arm64 -O2 -Wall -Wextra -Werror -I"$mdir" -c "$mdir/guest_sys.c" -o "$OUT/host/guest_sys.o"
	clang -O2 -Wall -Wextra -Werror -I"$mdir" -c "$mdir/winalloc.c" -o "$OUT/host/winalloc.o"
}
build_host() { # MLDR_DIR HOST_SRC OUT_BIN
	local mdir="$1" hsrc="$2" hbin="$3"
	build_mldr "$mdir" || return 1
	# shellcheck disable=SC2086
	eval c++ "$FLAGS" -I'"$FEX_DIR"' -I'"$mdir"' -Wno-unused-parameter -fno-color-diagnostics \
		-o '"$hbin"' '"$hsrc"' '"$OUT/host/macho_map.o"' '"$OUT/host/gmem.o"' \
		'"$OUT/host/binder.o"' '"$OUT/host/guest_sys.o"' '"$OUT/host/winalloc.o"' $LIBS 2>"$OUT/host_build.log" || { tail -30 "$OUT/host_build.log"; return 1; }
	codesign -s - -f "$hbin" 2>/dev/null
}
HOST="$OUT/host/fex_host"
build_host "$MLDR" "$FEX_DIR/fex_host.cpp" "$HOST" || fail "fex_host build failed"

echo "== 2. build i386 libSystem, libdmath, libdtag, libdhuge, cycle/overlap fixtures (-O2) and arm64 ref"
JOBS="${JOBS:-4}" /bin/bash "$LIBSYS/build.sh" "$LIBSYS" "$OUT/lib" i386 > "$OUT/libc.log" 2>&1 || { tail -30 "$OUT/libc.log"; exit 1; }
LIB="$OUT/lib/libSystem.B.dylib"
LIB_UNDEF="$(nm -u "$LIB")" || fail "nm failed on libSystem"
[ -z "$LIB_UNDEF" ] || fail "i386 libSystem has undefined symbols"

i386_cc -c "$IG/libdmath.c" -o "$OUT/lib/libdmath.o"
"$LD64" -arch i386 -dylib -macosx_version_min 10.6 -bind_at_load -install_name /usr/lib/libdmath.dylib \
	-o "$OUT/lib/libdmath.dylib" "$OUT/lib/libdmath.o" "$LIB"
DMATH="$OUT/lib/libdmath.dylib"
DMATH_EXPORTS="$(nm -gU "$DMATH")" || fail "nm failed on libdmath"
"$DYLDINFO" -weak_bind "$DMATH" | grep -q 'no weak binding' || fail "libdmath emitted weak bindings"
"$DYLDINFO" -lazy_bind "$DMATH" | grep -q 'no compressed lazy binding info' || fail "libdmath emitted lazy bindings"
DMATH_DEPS="$("$DYLDINFO" -bind "$DMATH" 2>&1 | awk 'NR>2 && NF>=7 {print $6}' | sort -u | tr '\n' ' ')"
[ "$DMATH_DEPS" = "libSystem " ] || fail "libdmath unexpected bind deps: '$DMATH_DEPS'"

# 3rd dylib with __mod_init_func (proves <1 GiB stepping and dependency-order init).
cat > "$OUT/lib/libdtag.c" <<'EOF'
#include <stdint.h>
static uint32_t tag_init_val = 0, tag_init_count = 0;
__attribute__((constructor)) static void dtag_init(void) { tag_init_val = 0x20260790u; tag_init_count++; }
uint32_t dtag_value(void) { return tag_init_val; }
uint32_t dtag_init_count(void) { return tag_init_count; }
EOF
i386_cc -c "$OUT/lib/libdtag.c" -o "$OUT/lib/libdtag.o"
"$LD64" -arch i386 -dylib -macosx_version_min 10.6 -bind_at_load -install_name /usr/lib/libdtag.dylib \
	-o "$OUT/lib/libdtag.dylib" "$OUT/lib/libdtag.o"
DTAG="$OUT/lib/libdtag.dylib"

# >16 MiB dylib (proves multi-step 16 MiB span >= 0x02000000).
printf '.zerofill __DATA,__bss,_huge_pad,0x01400000,12\n' > "$OUT/lib/huge_pad.s"
clang -target i386-apple-macos10.6 -c "$OUT/lib/huge_pad.s" -o "$OUT/lib/huge_pad.o"
printf '#include <stdint.h>\nuint32_t dhuge_value(void) { return 0x16000020u; }\n' > "$OUT/lib/libdhuge.c"
i386_cc -c "$OUT/lib/libdhuge.c" -o "$OUT/lib/libdhuge.o"
"$LD64" -arch i386 -dylib -macosx_version_min 10.6 -bind_at_load -install_name /usr/lib/libdhuge.dylib \
	-o "$OUT/lib/libdhuge.dylib" "$OUT/lib/libdhuge.o" "$OUT/lib/huge_pad.o"
DHUGE="$OUT/lib/libdhuge.dylib"

# Stack-overlap dylib: mapped at 0x80000000+, extends across kStack32Lo (0xB0000000).
printf '.zerofill __DATA,__bss,_ov_pad,0x32000000,12\n' > "$OUT/lib/ov_pad.s"
clang -target i386-apple-macos10.6 -c "$OUT/lib/ov_pad.s" -o "$OUT/lib/ov_pad.o"
"$LD64" -arch i386 -dylib -macosx_version_min 10.6 -bind_at_load -install_name /usr/lib/libdtag.dylib \
	-o "$OUT/lib/libstackov.dylib" "$OUT/lib/libdtag.o" "$OUT/lib/ov_pad.o"
STACKOV="$OUT/lib/libstackov.dylib"

# Cycle fixtures: self-cycle (libcycs -> libcycs) and mutual cycle (libcyca -> libcycb -> libcyca).
printf '#include <stdint.h>\nextern uint32_t cycb_fn(void);\nstatic uint32_t (*volatile p)(void) = cycb_fn;\nuint32_t cyca_fn(void) { return p ? p() : 1u; }\n' > "$OUT/lib/libcyca.c"
printf '#include <stdint.h>\nextern uint32_t cyca_fn(void);\nstatic uint32_t (*volatile p)(void) = cyca_fn;\nuint32_t cycb_fn(void) { return p ? p() : 2u; }\n' > "$OUT/lib/libcycb.c"
printf '#include <stdint.h>\nuint32_t cycb_fn(void) { return 2u; }\n' > "$OUT/lib/libcycb_stub.c"
i386_cc -c "$OUT/lib/libcyca.c" -o "$OUT/lib/libcyca.o"
i386_cc -c "$OUT/lib/libcycb.c" -o "$OUT/lib/libcycb.o"
i386_cc -c "$OUT/lib/libcycb_stub.c" -o "$OUT/lib/libcycb_stub.o"
"$LD64" -arch i386 -dylib -macosx_version_min 10.6 -bind_at_load -install_name /usr/lib/libcycb.dylib -o "$OUT/lib/libcycb_stub.dylib" "$OUT/lib/libcycb_stub.o"
"$LD64" -arch i386 -dylib -macosx_version_min 10.6 -bind_at_load -install_name /usr/lib/libcyca.dylib -o "$OUT/lib/libcyca.dylib" "$OUT/lib/libcyca.o" "$OUT/lib/libcycb_stub.dylib"
"$LD64" -arch i386 -dylib -macosx_version_min 10.6 -bind_at_load -install_name /usr/lib/libcycb.dylib -o "$OUT/lib/libcycb.dylib" "$OUT/lib/libcycb.o" "$OUT/lib/libcyca.dylib"
python3 -I - "$OUT/lib/libcyca.dylib" "$OUT/lib/libcycs.dylib" <<'PY'
import sys
src, dst = sys.argv[1:]
data = open(src, "rb").read()
a, b = b"/usr/lib/libcyca.dylib\0", b"/usr/lib/libcycb.dylib\0"
assert len(a) == len(b) and data.count(a) == 1 and data.count(b) == 1
open(dst, "wb").write(data.replace(b, a, 1))
PY

i386_cc -c "$IG/multidylib_test.c" -o "$OUT/g/multidylib_test.o"
"$LD64" -arch i386 -macosx_version_min 10.6 -e _main -bind_at_load -headerpad 0x1000 \
	-o "$OUT/g/multidylib_test" "$OUT/g/multidylib_test.o" "$LIB" "$DMATH"

cat > "$OUT/g/three_test.c" <<'EOF'
#include <stdint.h>
#include <stdio.h>
extern uint32_t dmath_get_ops(void);
extern uint32_t dtag_value(void);
extern uint32_t dtag_init_count(void);
static uint32_t exe_saw = 0;
__attribute__((constructor)) static void exe_init(void) { exe_saw = dtag_value(); }
int main(void) { printf("three=%08x,%08x,%u,%u\n", dtag_value(), exe_saw, dtag_init_count(), dmath_get_ops()); fflush(stdout); return 0; }
EOF
i386_cc -c "$OUT/g/three_test.c" -o "$OUT/g/three_test.o"
"$LD64" -arch i386 -macosx_version_min 10.6 -e _main -bind_at_load -headerpad 0x1000 \
	-o "$OUT/g/three_test" "$OUT/g/three_test.o" "$LIB" "$DMATH" "$DTAG"

cat > "$OUT/g/huge_test.c" <<'EOF'
#include <stdint.h>
#include <stdio.h>
extern uint32_t dhuge_value(void);
extern uint32_t dtag_value(void);
int main(void) { printf("huge=%08x,%08x\n", dhuge_value(), dtag_value()); fflush(stdout); return 0; }
EOF
i386_cc -c "$OUT/g/huge_test.c" -o "$OUT/g/huge_test.o"
"$LD64" -arch i386 -macosx_version_min 10.6 -e _main -bind_at_load -headerpad 0x1000 \
	-o "$OUT/g/huge_test" "$OUT/g/huge_test.o" "$LIB" "$DHUGE" "$DTAG"

cat > "$OUT/g/cyc_exe.c" <<'EOF'
#include <stdint.h>
extern uint32_t cyca_fn(void);
int main(void) { return (int)cyca_fn(); }
EOF
i386_cc -c "$OUT/g/cyc_exe.c" -o "$OUT/g/cyc_exe.o"
"$LD64" -arch i386 -macosx_version_min 10.6 -e _main -bind_at_load -headerpad 0x1000 \
	-o "$OUT/g/cyc_exe" "$OUT/g/cyc_exe.o" "$LIB" "$OUT/lib/libcyca.dylib"

python3 -I - "$OUT/g/multidylib_test" "$OUT/g/bad_sym" <<'PY'
import sys
src, dst = sys.argv[1:]
data = open(src, "rb").read()
target = b"_dmath_get_ops\0"
assert data.count(target) >= 1, "missing _dmath_get_ops symbol"
open(dst, "wb").write(data.replace(target, b"_dmath_no_such\0", 1))
PY

python3 -I "$FEX_DIR/mkguest.py" "$OUT/g/flat_hello.bin" --mode hello
clang -arch arm64 -O2 -Wall -Wextra -Werror "$IG/libdmath.c" "$IG/multidylib_test.c" -o "$OUT/g/multidylib_test_ref"
codesign -s - -f "$OUT/g/multidylib_test_ref" 2>/dev/null
echo "  ok: libdmath ($(printf '%s\n' "$DMATH_EXPORTS" | wc -l | tr -d ' ') exports), libdtag, libdhuge, cycle/overlap fixtures built at -O2"

check_spans() { # ERR_FILE EXPECT_COUNT [MIN_STEP_LABEL_A MIN_STEP_LABEL_B MIN_STEP_HEX]
	python3 -I - "$@" <<'PY' || return 4
import re, sys
err_path, want = sys.argv[1], int(sys.argv[2])
text = open(err_path).read()
spans = [(n, int(a, 16), int(b, 16)) for n, a, b in re.findall(r'^fex_host: span (\S+) (0x[0-9a-f]{16}) (0x[0-9a-f]{16})$', text, re.M)]
assert len(spans) == want, f"expected {want} spans, got {spans}"
by_name = {}
for i in range(len(spans)):
    ni, li, hi = spans[i]
    assert ni not in by_name, f"duplicate span {ni}: {spans}"
    by_name[ni] = (li, hi)
    assert li < hi, f"bad span {spans[i]}"
    if ni != "exe":
        assert 0x80000000 <= li and hi <= 0xb0000000, f"dylib span out of range: {spans[i]}"
    for j in range(i + 1, len(spans)):
        nj, lj, hj = spans[j]
        assert not (li < hj and lj < hi), f"overlapping spans: {spans[i]} and {spans[j]}"
if len(sys.argv) == 6:
    la, lb, min_step = sys.argv[3], sys.argv[4], int(sys.argv[5], 16)
    assert by_name[lb][0] - by_name[la][0] >= min_step, f"expected {lb}-{la} >= {hex(min_step)}, got {by_name}"
PY
}

check_core_err() { # ERR_FILE
	local err="$1" blocks
	grep -q '^fex_host: host arch=arm64 rosetta_translated=0$' "$err" || fail "($err): not native arm64"
	blocks="$(sed -n 's/^fex_host: translated_blocks=\([0-9]*\) guest_syscalls=[0-9]*$/\1/p' "$err")"
	[ "${blocks:-0}" -gt 0 ] 2>/dev/null || fail "($err): translated_blocks=${blocks:-none}"
}

run_pair() { # HOST_BIN LIB_BIN DMATH_BIN TAG [USE_DYLIB_FOR_LIBSYS]
	local hbin="$1" lbin="$2" dbin="$3" tag="$4" use_dy="${5:-0}"
	local rc=0
	bound "$OUT/g/multidylib_test_ref" > "$OUT/${tag}_ref.out" 2> "$OUT/${tag}_ref.err" || rc=$?
	[ "$rc" = 0 ] || return 2
	rc=0
	if [ "$use_dy" = 1 ]; then
		bound "$hbin" --mode i386 --dylib "/usr/lib/libSystem.B.dylib=$lbin" --dylib "/usr/lib/libdmath.dylib=$dbin" \
			"$OUT/g/multidylib_test" > "$OUT/${tag}_gst.out" 2> "$OUT/${tag}_gst.err" || rc=$?
	else
		bound "$hbin" --mode i386 --libsystem "$lbin" --dylib "/usr/lib/libdmath.dylib=$dbin" \
			"$OUT/g/multidylib_test" > "$OUT/${tag}_gst.out" 2> "$OUT/${tag}_gst.err" || rc=$?
	fi
	if [ "$rc" = 70 ] || [ "$rc" = 124 ] || [ "$rc" = 142 ] || [ "$rc" -ge 128 ]; then return 5; fi
	[ "$rc" = 0 ] || return 3
	cmp -s "$OUT/${tag}_ref.out" "$OUT/${tag}_gst.out" || return 4
}

echo "== 3. D0 differential run on FEX (i386)"
run_pair "$HOST" "$LIB" "$DMATH" "multi" 0 || {
	echo "FAIL: multidylib diff"
	diff -u "$OUT/multi_ref.out" "$OUT/multi_gst.out" || true
	tail -20 "$OUT/multi_gst.err" || true
	exit 4
}
check_core_err "$OUT/multi_gst.err"
check_spans "$OUT/multi_gst.err" 3 || fail "invalid or overlapping spans"
run_pair "$HOST" "$LIB" "$DMATH" "multi_dy" 1 || fail "pure --dylib mode failed"
check_core_err "$OUT/multi_dy_gst.err"
check_spans "$OUT/multi_dy_gst.err" 3 || fail "pure --dylib spans invalid"

rc=0
bound "$HOST" --mode i386 --libsystem "$LIB" --dylib "/usr/lib/libdmath.dylib=$DMATH" --dylib "/usr/lib/libdtag.dylib=$DTAG" \
	"$OUT/g/three_test" > "$OUT/three.out" 2> "$OUT/three.err" || rc=$?
[ "$rc" = 0 ] || fail "3-dylib run rc=$rc"
grep -qx 'three=20260790,20260790,1,0' "$OUT/three.out" || fail "3-dylib stdout mismatch: $(cat "$OUT/three.out")"
check_core_err "$OUT/three.err"
check_spans "$OUT/three.err" 4 || fail "3-dylib spans invalid"

rc=0
bound "$HOST" --mode i386 --libsystem "$LIB" --dylib "/usr/lib/libdhuge.dylib=$DHUGE" --dylib "/usr/lib/libdtag.dylib=$DTAG" \
	"$OUT/g/huge_test" > "$OUT/huge.out" 2> "$OUT/huge.err" || rc=$?
[ "$rc" = 0 ] || fail "huge dylib run rc=$rc"
grep -qx 'huge=16000020,20260790' "$OUT/huge.out" || fail "huge dylib stdout mismatch: $(cat "$OUT/huge.out")"
check_core_err "$OUT/huge.err"
check_spans "$OUT/huge.err" 4 /usr/lib/libdhuge.dylib /usr/lib/libdtag.dylib 0x02000000 || fail "huge dylib spans invalid"
echo "  ok: exact D0 match (2-dylib + pure --dylib + 3-dylib w/ dep-order init + >16 MiB dylib)"
echo "--- multidylib stdout ---"
cat "$OUT/multi_gst.out"

echo "== 4. negative CLI and loader checks"
neg() { # NAME SUBSTR ARGS...
	local name="$1" want="$2"; shift 2
	local rc=0
	bound "$HOST" --mode i386 "$@" > "$OUT/neg.out" 2> "$OUT/neg.err" < /dev/null || rc=$?
	if [ "$rc" != 70 ] || [ -s "$OUT/neg.out" ] || ! grep -qF -- "$want" "$OUT/neg.err"; then
		fail "neg '$name': rc=$rc stderr=$(tail -2 "$OUT/neg.err")"
	fi
	echo "  ok: neg '$name'"
}
LONG_GUEST="/usr/lib/$(printf '%0113d' 0 | tr 0 a).dylib"
neg "missing =" "expects GUEST_PATH=HOST_PATH" --libsystem "$LIB" --dylib "/usr/lib/libdmath.dylib" "$OUT/g/multidylib_test"
neg "missing --dylib value" "usage: fex_host" --dylib
neg "empty guest path" "guest path must be 1 to" --libsystem "$LIB" --dylib "=$DMATH" "$OUT/g/multidylib_test"
neg "guest path at MACHO_NAME_MAX" "guest path must be 1 to 127 bytes" --libsystem "$LIB" --dylib "$LONG_GUEST=$DMATH" "$OUT/g/multidylib_test"
rc=0
bound "$HOST" --mode x86_64 --dylib "/usr/lib/libdmath.dylib=$DMATH" "$OUT/g/flat_hello.bin" > "$OUT/neg.out" 2> "$OUT/neg.err" < /dev/null || rc=$?
[ "$rc" = 70 ] && [ ! -s "$OUT/neg.out" ] && grep -qF -- "--dylib is for Mach-O guests only" "$OUT/neg.err" || fail "neg 'dylib on flat image': rc=$rc stderr=$(tail -2 "$OUT/neg.err")"
echo "  ok: neg 'dylib on flat image'"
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

echo "== 5. mutation probes"
mut_host() { # NAME WANT_RC WANT_SUBSTR OLD NEW ARGS...
	local name="$1" want_rc="$2" want_msg="$3" old="$4" new="$5"; shift 5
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
	build_host "$MLDR" "$msrc" "$mbin" || fail "mutation $name did not build"
	local mrc=0
	bound "$mbin" --mode i386 "$@" > "$OUT/mut_${name}.out" 2> "$OUT/mut_${name}.err" || mrc=$?
	if [ "$mrc" != "$want_rc" ]; then fail "mutation $name unexpected rc=$mrc (want $want_rc) stderr=$(tail -2 "$OUT/mut_${name}.err")"; fi
	if [ -n "$want_msg" ] && ! grep -qF -- "$want_msg" "$OUT/mut_${name}.err"; then fail "mutation $name missing '$want_msg' in stderr=$(tail -2 "$OUT/mut_${name}.err")"; fi
	echo "  ok: mutation '$name' caught (rc=$mrc)"
}

mut_host dylib_allow_dup 0 "" \
	'if (strcmp(g_dylibs[j].guest, guest) == 0) die("duplicate --dylib mapping for %s", guest);' \
	'if (0) die("duplicate --dylib mapping for %s", guest);' \
	--libsystem "$LIB" --dylib "/usr/lib/libdmath.dylib=$DMATH" --dylib "/usr/lib/libdmath.dylib=$DMATH" "$OUT/g/multidylib_test"
mut_host dylib_allow_relative 70 "no mapping for dependency /usr/lib/libdmath.dylib" \
	'if (!guest[0] || guest[0] != '\''/'\'') die("%s guest path must be absolute: '\''%s'\''", opt, guest);' \
	'if (!guest[0]) die("%s guest path must be absolute: '\''%s'\''", opt, guest);' \
	--libsystem "$LIB" --dylib "libdmath.dylib=$DMATH" "$OUT/g/multidylib_test"
mut_host dylib_allow_missing_eq 70 "no mapping for dependency /usr/lib/libdmath.dylib" \
	'if (!eq) die("--dylib expects GUEST_PATH=HOST_PATH, got '\''%s'\''", spec);' \
	'if (!eq) return;' \
	--libsystem "$LIB" --dylib "/usr/lib/libdmath.dylib" "$OUT/g/multidylib_test"
mut_host dylib_allow_missing_dep 70 "bind ordinal names a dylib that is not loaded" \
	'if (strcmp(dep, "/usr/lib/libSystem.B.dylib") != 0 || !g_libsystem) die("no mapping for dependency %s", dep);' \
	'' \
	--libsystem "$LIB" "$OUT/g/multidylib_test"

mm_dir="$OUT/mut_mldr"
rm -rf "$mm_dir"; cp -R "$MLDR" "$mm_dir"
python3 -I - "$MLDR/macho_map.c" "$mm_dir/macho_map.c" <<'PY' || fail "mutation i386_1gib_step anchor check failed"
import sys
src, dst = sys.argv[1:]
text = open(src).read()
old = "if (arch->guest_hi <= 0x100000000ull) {"
assert text.count(old) == 1, f"anchor count={text.count(old)}"
open(dst, "w").write(text.replace(old, "if (0) {", 1))
PY
build_host "$mm_dir" "$FEX_DIR/fex_host.cpp" "$OUT/mut_host_1gib" || fail "mutation i386_1gib_step did not build"
mrc=0
bound "$OUT/mut_host_1gib" --mode i386 --libsystem "$LIB" --dylib "/usr/lib/libdmath.dylib=$DMATH" --dylib "/usr/lib/libdtag.dylib=$DTAG" \
	"$OUT/g/three_test" > "$OUT/mut_step.out" 2> "$OUT/mut_step.err" || mrc=$?
[ "$mrc" = 70 ] && grep -qF "segment outside guest window" "$OUT/mut_step.err" || fail "mutation i386_1gib_step unexpected rc=$mrc"
echo "  ok: mutation 'i386_1gib_step' caught (rc=$mrc)"

echo "i386_multidylib OK"
