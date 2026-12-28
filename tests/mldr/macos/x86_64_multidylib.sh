#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Multi-dylib x86_64 loader harness under FEX (arm64 host): verifies transitive
# repeatable --dylib, cross-dylib calls and data imports, post-order init across
# both 0x9 (S_MOD_INIT_FUNC_POINTERS) and 0x16 (S_INIT_FUNC_OFFSETS) sections,
# 16B SysV stack alignment, >= 1 GiB slide spacing, utimes/futimes(NULL),
# futimes(dup(1), NULL) EBADF guard, negative CLI/loader checks (cycles, bad
# specs, flat guest, stack/mmap/glue overlaps), and 5 strict mutation probes.
# Compatible with /bin/bash 3.2.57. Env: OUT, HOST_OUT, MUSL, FEX_OUT, JOBS.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/x86_64_multidylib}"
HOST_OUT="${HOST_OUT:-$OUT/host}"
MUSL="${MUSL:-$REPO/build-macos/musl}"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
MLDR="$REPO/src/startup/mldr/macos"
LIBSYS="$REPO/src/startup/mldr/macos/libsystem"
XG="$HERE/x86guest"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
for t in ninja python3 perl clang c++ nm otool; do command -v "$t" >/dev/null || { echo "FAIL: $t not found"; exit 2; }; done
[ -d "$MUSL/src" ] || { echo "FAIL: MUSL=$MUSL missing"; exit 2; }
export MUSL

mkdir -p "$OUT/lib" "$OUT/g" "$OUT/tmp" "$HOST_OUT"
cleanup() {
	local rc=$?
	if [ "$rc" = 0 ] && [ -n "${OUT:-}" ] && [ -d "$OUT" ]; then
		rm -rf "$OUT/mut_"* "$OUT/tmp/"* 2>/dev/null || true
	fi
}
trap cleanup EXIT
fail() { echo "FAIL: $*"; exit 4; }
bound() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }

X64_INC="$(clang -target x86_64-apple-macos10.12 -print-file-name=include)"
x64_cc() {
	local tgt="$1"; shift
	clang -target "$tgt" -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin \
		-fno-stack-protector -fPIC -nostdinc -I"$LIBSYS/libc/include" -isystem "$X64_INC" "$@"
}

echo "== 1. build fex_host (reading cached FEX_OUT read-only, isolated HOST_OUT)"
B="$FEX_OUT/build"
if [ ! -f "$B/FEXCore/Source/libFEXCore.a" ]; then
	env BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$HOST_OUT" MLDR_DIR="$MLDR" JOBS="${JOBS:-4}" \
		"$FEX_DIR/run.sh" > "$OUT/host.log" 2>&1 || { tail -30 "$OUT/host.log"; exit 1; }
fi
FLAGS="$(ninja -C "$B" -t commands FEXCore | grep 'Interface/Core/Core.cpp$' | sed -e 's|^[^ ]* ||' -e 's| -MD .*||' || true)"
[ -n "$FLAGS" ] || fail "cannot read FEXCore compile flags from $B"
LIBS="$(find "$B" -name '*.a' ! -name 'libJemallocLibs.a' | sort | tr '\n' ' ')"
build_mldr() { # MLDR_DIR
	local mdir="$1" f
	for f in macho_map gmem binder; do
		clang -arch arm64 -O2 -Wall -Wextra -Werror -fno-builtin -fno-stack-protector -ffreestanding \
			-I"$mdir" -I"$REPO/src/startup/mldr" -c "$mdir/$f.c" -o "$HOST_OUT/$f.o"
	done
	clang -arch arm64 -O2 -Wall -Wextra -Werror -I"$mdir" -c "$mdir/guest_sys.c" -o "$HOST_OUT/guest_sys.o"
	clang -O2 -Wall -Wextra -Werror -I"$mdir" -c "$mdir/winalloc.c" -o "$HOST_OUT/winalloc.o"
}
build_host() { # MLDR_DIR HOST_SRC OUT_BIN
	local mdir="$1" hsrc="$2" hbin="$3"
	build_mldr "$mdir" || return 1
	# shellcheck disable=SC2086
	eval c++ "$FLAGS" -I'"$FEX_DIR"' -I'"$mdir"' -Wno-unused-parameter -fno-color-diagnostics \
		-o '"$hbin"' '"$hsrc"' '"$HOST_OUT/macho_map.o"' '"$HOST_OUT/gmem.o"' \
		'"$HOST_OUT/binder.o"' '"$HOST_OUT/guest_sys.o"' '"$HOST_OUT/winalloc.o"' $LIBS 2>"$OUT/host_build.log" || { tail -30 "$OUT/host_build.log"; return 1; }
	codesign -s - -f "$hbin" 2>/dev/null
}
HOST="$HOST_OUT/fex_host"
build_host "$MLDR" "$FEX_DIR/fex_host.cpp" "$HOST" || fail "fex_host build failed"

echo "== 2. build x86_64 libSystem, libdmath64 (0x9), libdextra64 (0x16), libdthird64, cycle/overlap fixtures"
JOBS="${JOBS:-4}" /bin/bash "$LIBSYS/build.sh" "$LIBSYS" "$OUT/lib" x86_64 > "$OUT/libc.log" 2>&1 || { tail -30 "$OUT/libc.log"; exit 1; }
LIB="$OUT/lib/libSystem.B.dylib"
mkdir -p "$OUT/g/tbd"
cp "$LIBSYS/libSystem_x86_64.tbd" "$OUT/g/tbd/libSystem.tbd"
x64_link_common=(-dynamiclib -nostdlib -Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache -Wl,-bind_at_load)

# libdmath64.dylib: macos10.12 -> emits S_MOD_INIT_FUNC_POINTERS (0x9)
x64_cc x86_64-apple-macos10.12 -c "$XG/libdmath64.c" -o "$OUT/lib/libdmath64.o"
clang -target x86_64-apple-macos10.12 "${x64_link_common[@]}" \
	-install_name /usr/lib/libdmath64.dylib -L"$OUT/g/tbd" -lSystem \
	"$OUT/lib/libdmath64.o" -o "$OUT/lib/libdmath64.dylib"
DMATH="$OUT/lib/libdmath64.dylib"
otool -l "$DMATH" | awk '$1=="Section"{f=0} $1=="sectname" && $2=="__mod_init_func"{f=1} f && $1=="flags"{print $2; exit}' | grep -qE '^0x[0-9a-fA-F]*09$' || fail "libdmath64 lacks 0x09 __mod_init_func"

# libdextra64.dylib: macos12 + -Wl,-init_offsets -> emits S_INIT_FUNC_OFFSETS (0x16)
x64_cc x86_64-apple-macos12 -c "$XG/libdextra64.c" -o "$OUT/lib/libdextra64.o"
clang -target x86_64-apple-macos12 "${x64_link_common[@]}" -Wl,-init_offsets \
	-install_name /usr/lib/libdextra64.dylib -L"$OUT/g/tbd" -lSystem "$DMATH" \
	"$OUT/lib/libdextra64.o" -o "$OUT/lib/libdextra64.dylib"
DEXTRA="$OUT/lib/libdextra64.dylib"
otool -l "$DEXTRA" | awk '$1=="Section"{f=0} $1=="sectname" && $2=="__init_offsets"{f=1} f && $1=="flags"{print $2; exit}' | grep -qE '^0x[0-9a-fA-F]*16$' || fail "libdextra64 lacks 0x16 __init_offsets"

# 3rd dylib (proves 3-dylib post-order and >= 1 GiB stepping across 5 total spans)
cat > "$OUT/lib/libdthird64.c" <<'EOF'
extern void dmath64_record(int tag);
__attribute__((constructor)) static void dthird64_init(void) { dmath64_record(4); }
int dthird64_val(void) { return 44; }
EOF
x64_cc x86_64-apple-macos10.12 -c "$OUT/lib/libdthird64.c" -o "$OUT/lib/libdthird64.o"
clang -target x86_64-apple-macos10.12 "${x64_link_common[@]}" \
	-install_name /usr/lib/libdthird64.dylib -L"$OUT/g/tbd" -lSystem "$DMATH" \
	"$OUT/lib/libdthird64.o" -o "$OUT/lib/libdthird64.dylib"
DTHIRD="$OUT/lib/libdthird64.dylib"

# Oversized dylib fixture:
# On x86_64, macho_map.c starts reloc_next at 0x880000000 (30 GiB left before 0x1000000000),
# above kGlue (0x1f0000000), kStack64 (0x200000000), and kMmapHi (0x800000000).
# A 32 GiB zerofill (0x800000000) exceeds the remaining 64 GiB window ("segment outside guest window").
printf '.zerofill __DATA,__bss,_ov_pad64,0x800000000,12\n' > "$OUT/lib/ov64_pad.s"
clang -target x86_64-apple-macos10.12 -c "$OUT/lib/ov64_pad.s" -o "$OUT/lib/ov64_pad.o"
printf 'int ov_val(void) { return 1; }\n' > "$OUT/lib/ov.c"
x64_cc x86_64-apple-macos10.12 -c "$OUT/lib/ov.c" -o "$OUT/lib/ov.o"
clang -target x86_64-apple-macos10.12 "${x64_link_common[@]}" \
	-install_name /usr/lib/libdmath64.dylib -L"$OUT/g/tbd" -lSystem "$OUT/lib/ov.o" "$OUT/lib/ov64_pad.o" -o "$OUT/lib/libov_win64.dylib"

# >1 GiB dylib (proves multi-step 1 GiB spacing >= 0x80000000 between dylibs).
printf '.zerofill __DATA,__bss,_huge64_pad,0x41000000,12\n' > "$OUT/lib/huge64_pad.s"
clang -target x86_64-apple-macos10.12 -c "$OUT/lib/huge64_pad.s" -o "$OUT/lib/huge64_pad.o"
printf 'int dhuge64_val(void) { return 0x6401;\n}\n' > "$OUT/lib/libdhuge64.c"
x64_cc x86_64-apple-macos10.12 -c "$OUT/lib/libdhuge64.c" -o "$OUT/lib/libdhuge64.o"
clang -target x86_64-apple-macos10.12 "${x64_link_common[@]}" \
	-install_name /usr/lib/libdhuge64.dylib -L"$OUT/g/tbd" -lSystem "$OUT/lib/libdhuge64.o" "$OUT/lib/huge64_pad.o" -o "$OUT/lib/libdhuge64.dylib"
DHUGE="$OUT/lib/libdhuge64.dylib"

# Cycle fixtures: mutual cycle (libcyca64 -> libcycb64 -> libcyca64) and self-cycle.
printf 'extern int cycb_fn(void); static int (*volatile p)(void) = cycb_fn; int cyca_fn(void) { return p ? p() : 1; }\n' > "$OUT/lib/libcyca64.c"
printf 'extern int cyca_fn(void); static int (*volatile p)(void) = cyca_fn; int cycb_fn(void) { return p ? p() : 2; }\n' > "$OUT/lib/libcycb64.c"
printf 'int cycb_fn(void) { return 2; }\n' > "$OUT/lib/libcycb64_stub.c"
x64_cc x86_64-apple-macos10.12 -c "$OUT/lib/libcyca64.c" -o "$OUT/lib/libcyca64.o"
x64_cc x86_64-apple-macos10.12 -c "$OUT/lib/libcycb64.c" -o "$OUT/lib/libcycb64.o"
x64_cc x86_64-apple-macos10.12 -c "$OUT/lib/libcycb64_stub.c" -o "$OUT/lib/libcycb64_stub.o"
clang -target x86_64-apple-macos10.12 "${x64_link_common[@]}" -install_name /usr/lib/libcycb64.dylib -L"$OUT/g/tbd" -lSystem \
	"$OUT/lib/libcycb64_stub.o" -o "$OUT/lib/libcycb64_stub.dylib"
clang -target x86_64-apple-macos10.12 "${x64_link_common[@]}" -install_name /usr/lib/libcyca64.dylib -L"$OUT/g/tbd" -lSystem \
	"$OUT/lib/libcyca64.o" "$OUT/lib/libcycb64_stub.dylib" -o "$OUT/lib/libcyca64.dylib"
clang -target x86_64-apple-macos10.12 "${x64_link_common[@]}" -install_name /usr/lib/libcycb64.dylib -L"$OUT/g/tbd" -lSystem \
	"$OUT/lib/libcycb64.o" "$OUT/lib/libcyca64.dylib" -o "$OUT/lib/libcycb64.dylib"
python3 -I - "$OUT/lib/libcyca64.dylib" "$OUT/lib/libcycs64.dylib" <<'PY'
import sys
data = open(sys.argv[1], "rb").read()
a, b = b"/usr/lib/libcyca64.dylib\0", b"/usr/lib/libcycb64.dylib\0"
assert len(a) == len(b) and data.count(a) == 1 and data.count(b) == 1
open(sys.argv[2], "wb").write(data.replace(b, a, 1))
PY

# Main executables + arm64 reference
x64_cc x86_64-apple-macos10.12 -c "$XG/multidylib_main.c" -o "$OUT/g/multidylib_main.o"
clang -target x86_64-apple-macos10.12 -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load -Wl,-headerpad,0x1000 \
	-L"$OUT/g/tbd" -lSystem "$DEXTRA" "$DMATH" "$OUT/g/multidylib_main.o" -o "$OUT/g/multidylib_main"

cat > "$OUT/g/three64.c" <<'EOF'
#include <stdio.h>
extern int dmath64_order_len(void);
extern int dmath64_order_at(int i);
extern int dextra64_compute(int a, int b);
extern int dthird64_val(void);
int main(void) {
	int n = dmath64_order_len();
	printf("three=");
	for (int i = 0; i < n; i++) printf("%s%d", i ? "," : "", dmath64_order_at(i));
	printf(":%d:%d\n", dextra64_compute(1, 2), dthird64_val());
	fflush(stdout);
	return 0;
}
EOF
x64_cc x86_64-apple-macos10.12 -c "$OUT/g/three64.c" -o "$OUT/g/three64.o"
clang -target x86_64-apple-macos10.12 -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load -Wl,-headerpad,0x1000 \
	-L"$OUT/g/tbd" -lSystem "$DEXTRA" "$DTHIRD" "$DMATH" "$OUT/g/three64.o" -o "$OUT/g/three64"

printf 'extern int cyca_fn(void); int main(void) { return cyca_fn(); }\n' > "$OUT/g/cyc64.c"
x64_cc x86_64-apple-macos10.12 -c "$OUT/g/cyc64.c" -o "$OUT/g/cyc64.o"
clang -target x86_64-apple-macos10.12 -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load -Wl,-headerpad,0x1000 \
	-L"$OUT/g/tbd" -lSystem "$OUT/lib/libcyca64.dylib" "$OUT/g/cyc64.o" -o "$OUT/g/cyc64"

cat > "$OUT/g/huge64.c" <<'EOF'
#include <stdio.h>
extern int dhuge64_val(void);
extern int dmath64_add(int a, int b);
int main(void) { printf("huge64=%x,%d\n", dhuge64_val(), dmath64_add(1, 2)); fflush(stdout); return 0; }
EOF
x64_cc x86_64-apple-macos10.12 -c "$OUT/g/huge64.c" -o "$OUT/g/huge64.o"
clang -target x86_64-apple-macos10.12 -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load -Wl,-headerpad,0x1000 \
	-L"$OUT/g/tbd" -lSystem "$DHUGE" "$DMATH" "$OUT/g/huge64.o" -o "$OUT/g/huge64"

python3 -I "$FEX_DIR/mkguest.py" "$OUT/g/flat_hello.bin" --mode hello
clang -arch arm64 -O2 -Wall -Wextra -Werror "$XG/libdmath64.c" "$XG/libdextra64.c" "$XG/multidylib_main.c" -o "$OUT/g/multidylib_ref"
codesign -s - -f "$OUT/g/multidylib_ref" 2>/dev/null
echo "  ok: libdmath64 (0x9), libdextra64 (0x16), libdthird64, cycle/overlap fixtures built at -O2"

check_spans() { # ERR_FILE EXPECT_COUNT [MIN_STEP_HEX]
	python3 -I - "$@" <<'PY' || return 4
import re, sys
err_path, want = sys.argv[1], int(sys.argv[2])
text = open(err_path).read()
spans = [(n, int(a, 16), int(b, 16)) for n, a, b in re.findall(r'^fex_host: span (\S+) (0x[0-9a-f]{16}) (0x[0-9a-f]{16})$', text, re.M)]
assert len(spans) == want, f"expected {want} spans, got {spans}"
seen = set()
dy_lo = []
for i, (ni, li, hi) in enumerate(spans):
    assert ni not in seen, f"duplicate span {ni}"
    seen.add(ni)
    assert li < hi, f"bad span {spans[i]}"
    if ni != "exe":
        assert 0x880000000 <= li and hi <= 0x1000000000, f"dylib span out of range: {spans[i]}"
        dy_lo.append(li)
    for j in range(i + 1, len(spans)):
        nj, lj, hj = spans[j]
        assert not (li < hj and lj < hi), f"overlapping spans: {spans[i]} and {spans[j]}"
if len(sys.argv) == 4:
    step = int(sys.argv[3], 16)
    dy_lo.sort()
    for a, b in zip(dy_lo, dy_lo[1:]):
        assert b - a >= step, f"expected >= {hex(step)} dylib spacing, got {[hex(x) for x in dy_lo]}"
PY
}

check_core_err() {
	local err="$1" blocks
	grep -q '^fex_host: host arch=arm64 rosetta_translated=0$' "$err" || fail "($err): not native arm64"
	blocks="$(sed -n 's/^fex_host: translated_blocks=\([0-9]*\) guest_syscalls=[0-9]*$/\1/p' "$err")"
	[ "${blocks:-0}" -gt 0 ] 2>/dev/null || fail "($err): translated_blocks=${blocks:-none}"
}

echo "== 3. D0 differential run on FEX (x86_64)"
bound "$OUT/g/multidylib_ref" "$OUT/tmp" > "$OUT/multi_ref.out" 2> "$OUT/multi_ref.err" || fail "arm64 ref failed"
rc=0
bound "$HOST" --mode x86_64 --libsystem "$LIB" \
	--dylib "/usr/lib/libdmath64.dylib=$DMATH" \
	--dylib "/usr/lib/libdextra64.dylib=$DEXTRA" \
	"$OUT/g/multidylib_main" "$OUT/tmp" > "$OUT/multi_gst.out" 2> "$OUT/multi_gst.err" || rc=$?
[ "$rc" = 0 ] || { tail -20 "$OUT/multi_gst.err"; fail "multidylib_main rc=$rc"; }
cmp -s "$OUT/multi_ref.out" "$OUT/multi_gst.out" || { diff -u "$OUT/multi_ref.out" "$OUT/multi_gst.out" || true; fail "D0 stdout mismatch"; }
check_core_err "$OUT/multi_gst.err"
check_spans "$OUT/multi_gst.err" 4 0x40000000 || fail "multidylib spans invalid"
cat "$OUT/multi_gst.out"

rc=0
bound "$HOST" --mode x86_64 --libsystem "$LIB" \
	--dylib "/usr/lib/libdmath64.dylib=$DMATH" \
	--dylib "/usr/lib/libdextra64.dylib=$DEXTRA" \
	--dylib "/usr/lib/libdthird64.dylib=$DTHIRD" \
	"$OUT/g/three64" > "$OUT/three64.out" 2> "$OUT/three64.err" || rc=$?
[ "$rc" = 0 ] || { tail -20 "$OUT/three64.err"; fail "three64 rc=$rc"; }
grep -qx 'three=1,2,4:375:44' "$OUT/three64.out" || fail "three64 stdout mismatch: $(cat "$OUT/three64.out")"
check_core_err "$OUT/three64.err"
check_spans "$OUT/three64.err" 5 0x40000000 || fail "three64 spans invalid"

# 1 GiB-step huge dylib check (libdhuge64 span >= 0x41000000 -> rounded to 0x80000000)
rc=0
bound "$HOST" --mode x86_64 --libsystem "$LIB" \
	--dylib "/usr/lib/libdhuge64.dylib=$DHUGE" \
	--dylib "/usr/lib/libdmath64.dylib=$DMATH" \
	"$OUT/g/huge64" > "$OUT/huge64.out" 2> "$OUT/huge64.err" || rc=$?
[ "$rc" = 0 ] && grep -qx 'huge64=6401,126' "$OUT/huge64.out" || fail "huge64 failed: rc=$rc out=$(cat "$OUT/huge64.out") err=$(tail -2 "$OUT/huge64.err")"
check_core_err "$OUT/huge64.err"
check_spans "$OUT/huge64.err" 4 0x40000000 || fail "huge64 spans invalid"
python3 -I - "$OUT/huge64.err" <<'PY' || fail "huge64 span spacing < 0x80000000"
import re, sys
spans = {n: (int(a, 16), int(b, 16)) for n, a, b in re.findall(r'^fex_host: span (\S+) (0x[0-9a-f]{16}) (0x[0-9a-f]{16})$', open(sys.argv[1]).read(), re.M)}
h_lo, _ = spans["/usr/lib/libdhuge64.dylib"]
m_lo, _ = spans["/usr/lib/libdmath64.dylib"]
assert m_lo - h_lo >= 0x80000000, f"expected >= 2 GiB step, got {hex(m_lo - h_lo)}"
PY

rc=0
bound "$HOST" --mode x86_64 --libsystem "$LIB" \
	--dylib "/usr/lib/libdmath64.dylib=$DMATH" \
	--dylib "/usr/lib/libdextra64.dylib=$DEXTRA" \
	"$OUT/g/multidylib_main" guards > "$OUT/guards.out" 2> "$OUT/guards.err" || rc=$?
[ "$rc" = 0 ] && grep -qx 'futimes_dup_stdout=-1/9' "$OUT/guards.out" || fail "futimes(dup(1), NULL) guard failed: rc=$rc out=$(cat "$OUT/guards.out")"
check_core_err "$OUT/guards.err"
echo "  ok: exact D0 match (0x9 + 0x16 + 3-dylib >= 1 GiB spacing + futimes(dup(1)) EBADF)"

echo "== 4. negative CLI and loader checks"
neg() { # NAME WANT_SUBSTR ARGS...
	local name="$1" want="$2"; shift 2
	local rc=0
	bound "$HOST" --mode x86_64 "$@" > "$OUT/neg.out" 2> "$OUT/neg.err" < /dev/null || rc=$?
	if [ "$rc" != 70 ] || [ -s "$OUT/neg.out" ] || ! grep -qF -- "$want" "$OUT/neg.err"; then
		fail "neg '$name': rc=$rc stderr=$(tail -2 "$OUT/neg.err")"
	fi
	echo "  ok: neg '$name'"
}
LONG_GUEST="/usr/lib/$(printf '%0113d' 0 | tr 0 a).dylib"
neg "missing --dylib for libdextra64" "no mapping for dependency /usr/lib/libdextra64.dylib" --libsystem "$LIB" --dylib "/usr/lib/libdmath64.dylib=$DMATH" "$OUT/g/multidylib_main"
neg "missing =" "expects GUEST_PATH=HOST_PATH" --libsystem "$LIB" --dylib "/usr/lib/libdmath64.dylib" "$OUT/g/multidylib_main"
neg "empty guest path" "guest path must be 1 to" --libsystem "$LIB" --dylib "=$DMATH" "$OUT/g/multidylib_main"
neg "guest path at MACHO_NAME_MAX" "guest path must be 1 to 127 bytes" --libsystem "$LIB" --dylib "$LONG_GUEST=$DMATH" "$OUT/g/multidylib_main"
neg "duplicate --dylib" "duplicate --dylib mapping" --libsystem "$LIB" --dylib "/usr/lib/libdmath64.dylib=$DMATH" --dylib "/usr/lib/libdmath64.dylib=$DMATH" "$OUT/g/multidylib_main"
neg "too many --dylib" "too many --dylib mappings" \
	--libsystem "$LIB" \
	--dylib "/usr/lib/l1.dylib=$DMATH" --dylib "/usr/lib/l2.dylib=$DMATH" \
	--dylib "/usr/lib/l3.dylib=$DMATH" --dylib "/usr/lib/l4.dylib=$DMATH" \
	--dylib "/usr/lib/l5.dylib=$DMATH" --dylib "/usr/lib/l6.dylib=$DMATH" \
	--dylib "/usr/lib/l7.dylib=$DMATH" --dylib "/usr/lib/l8.dylib=$DMATH" \
	"$OUT/g/multidylib_main"
neg "dylib on flat image" "--dylib is for Mach-O guests only" --dylib "/usr/lib/libdmath64.dylib=$DMATH" "$OUT/g/flat_hello.bin"
neg "self cyclic dependency" "cyclic dependency /usr/lib/libcyca64.dylib" --libsystem "$LIB" --dylib "/usr/lib/libcyca64.dylib=$OUT/lib/libcycs64.dylib" "$OUT/g/cyc64"
neg "mutual cyclic dependency" "cyclic dependency /usr/lib/libcyca64.dylib" --libsystem "$LIB" --dylib "/usr/lib/libcyca64.dylib=$OUT/lib/libcyca64.dylib" --dylib "/usr/lib/libcycb64.dylib=$OUT/lib/libcycb64.dylib" "$OUT/g/cyc64"
neg "oversized dylib exceeds 64 GiB window" "segment outside guest window" --libsystem "$LIB" --dylib "/usr/lib/libdmath64.dylib=$OUT/lib/libov_win64.dylib" --dylib "/usr/lib/libdextra64.dylib=$DEXTRA" "$OUT/g/multidylib_main"

echo "== 5. mutation probes (5 total)"
mut_host() { # NAME OLD NEW EXPECT_FAIL_MODE [ARGS...]
	local name="$1" old="$2" new="$3" emode="$4"; shift 4
	local msrc="$OUT/mut_${name}.cpp" mbin="$OUT/mut_host_${name}"
	python3 -I - "$FEX_DIR/fex_host.cpp" "$msrc" "$old" "$new" <<'PY' || fail "mutation $name anchor failed"
import sys
src, dst, old, new = sys.argv[1:]
text = open(src).read()
n = text.count(old)
if n != 1:
    sys.exit(f"anchor count={n} (expected 1)")
open(dst, "w").write(text.replace(old, new, 1))
PY
	build_host "$MLDR" "$msrc" "$mbin" || fail "mutation $name failed to build"
	local mrc=0
	bound "$mbin" --mode x86_64 "$@" > "$OUT/mut_${name}.out" 2> "$OUT/mut_${name}.err" || mrc=$?
	case "$emode" in
	order:*)
		local want_ord="${emode#order:}"
		[ "$mrc" = 0 ] && grep -qx "$want_ord" "$OUT/mut_${name}.out" || fail "mutation $name not caught (rc=$mrc want='$want_ord' out=$(cat "$OUT/mut_${name}.out"))"
		;;
	guards)
		[ "$mrc" = 3 ] && grep -qx 'futimes_dup_stdout=0/0' "$OUT/mut_${name}.out" || fail "mutation $name not caught (rc=$mrc out=$(cat "$OUT/mut_${name}.out"))"
		;;
	no_cycle_err)
		[ "$mrc" = 70 ] && ! grep -qF "cyclic dependency" "$OUT/mut_${name}.err" && grep -qE 'guest memory fault|guest ran too long \(alarm\)' "$OUT/mut_${name}.err" || fail "mutation $name not caught (rc=$mrc stderr=$(tail -2 "$OUT/mut_${name}.err"))"
		;;
	crash70)
		[ "$mrc" = 70 ] && grep -qF "not inside an executable segment" "$OUT/mut_${name}.err" || fail "mutation $name not caught (rc=$mrc stderr=$(tail -2 "$OUT/mut_${name}.err"))"
		;;
	ne70)
		[ "$mrc" != 70 ] || fail "mutation $name still exited 70 (stderr=$(tail -2 "$OUT/mut_${name}.err"))"
		;;
	esac
	echo "  ok: mutation '$name' caught (rc=$mrc)"
}

mut_host skip_dylib_init64 \
	'  else collect_mod_init_funcs64(g_loaded[idx], g_init_fns64);' \
	'  else if (strcmp(guest, "/usr/lib/libSystem.B.dylib") == 0) collect_mod_init_funcs64(g_loaded[idx], g_init_fns64);' \
	order:order=3 --libsystem "$LIB" --dylib "/usr/lib/libdmath64.dylib=$DMATH" --dylib "/usr/lib/libdextra64.dylib=$DEXTRA" "$OUT/g/multidylib_main" "$OUT/tmp"

mut_host break_init_offsets_16 \
	'        if (stype != 0x9u && stype != 0x16u) continue;' \
	'        if (stype != 0x9u) continue;' \
	order:order=1,3 --libsystem "$LIB" --dylib "/usr/lib/libdmath64.dylib=$DMATH" --dylib "/usr/lib/libdextra64.dylib=$DEXTRA" "$OUT/g/multidylib_main" "$OUT/tmp"

mut_host drop_init_offsets_rel_base \
	'            fn = hdr_seg->vmaddr + rel;' \
	'            fn = rel;' \
	crash70 --libsystem "$LIB" --dylib "/usr/lib/libdmath64.dylib=$DMATH" --dylib "/usr/lib/libdextra64.dylib=$DEXTRA" "$OUT/g/multidylib_main" "$OUT/tmp"

mut_host skip_cycle_check \
	'      if (g_loading[k] == 1) die("cyclic dependency %s", guest);' \
	'      if (0) die("cyclic dependency %s", guest);' \
	no_cycle_err --alarm 2 --libsystem "$LIB" --dylib "/usr/lib/libcyca64.dylib=$OUT/lib/libcyca64.dylib" --dylib "/usr/lib/libcycb64.dylib=$OUT/lib/libcycb64.dylib" "$OUT/g/cyc64"

mut_host futimes_allow_stdio_dup \
	'      if ((fd = host_fd(fdarg(a0), 0)) < 0 || guest_sys_shares_stdio(&g_sys, fdarg(a0))) {' \
	'      if ((fd = host_fd(fdarg(a0), 0)) < 0) {' \
	guards --libsystem "$LIB" --dylib "/usr/lib/libdmath64.dylib=$DMATH" --dylib "/usr/lib/libdextra64.dylib=$DEXTRA" "$OUT/g/multidylib_main" guards

echo "x86_64_multidylib OK"
