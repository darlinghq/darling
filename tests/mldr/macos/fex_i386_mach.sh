#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Release -O2 i386 int $0x81 Mach trap suite under FEX (arm64 host), D0 checks vs live macOS,
# negative gate checks (x86_64 int $0x81 -> #GP, i386 int $0x80 -26 -> refused), and 6 mutation probes.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
MLDR="$REPO/src/startup/mldr/macos"
LIBSYS_DIR="$REPO/src/startup/mldr/macos/libsystem"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
MUSL="${MUSL:-$REPO/build-macos/musl}"
LD64="${LD64:-$REPO/build-macos/toolchain/prefix/bin/powerpc-apple-darwin8-ld}"
OUT="${OUT:-$REPO/build-macos/tests/fex_i386_mach}"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
[ -x "$LD64" ] || { echo "FAIL: no cctools-port ld64 at $LD64"; exit 2; }
export LD64 MUSL
mkdir -p "$OUT/host" "$OUT/lib" "$OUT/neg"

fail() { echo "FAIL: $*"; exit 4; }

cleanup() {
	rm -f "$OUT"/fex_host_* "$OUT"/fex_host_*.cpp "$OUT"/fex_host_*.log 2>/dev/null || true
}
trap cleanup EXIT

echo "===== i386 int \$0x81 Mach traps under FEX (arm64 host, Release -O2)"
env BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$OUT/host" MLDR_DIR="$MLDR" JOBS="${JOBS:-4}" "$FEX_DIR/run.sh" > "$OUT/host.log" 2>&1 || { tail -30 "$OUT/host.log"; exit 1; }
HOST="$OUT/host/fex_host"
B="$FEX_OUT/build"
FLAGS="$(ninja -C "$B" -t commands FEXCore | grep 'Interface/Core/Core.cpp$' | sed -e 's|^[^ ]* ||' -e 's| -MD .*||' || true)"
[ -n "$FLAGS" ] || fail "cannot read FEXCore compile flags from $B"
LIBS="$(find "$B" -name '*.a' ! -name 'libJemallocLibs.a' | sort | tr '\n' ' ')"

"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$OUT/lib" i386 > "$OUT/lib.log" 2>&1 || { cat "$OUT/lib.log"; exit 1; }
LIB="$OUT/lib/libSystem.B.dylib"
if nm -u "$LIB" | grep -q .; then nm -u "$LIB"; fail "libSystem.B.dylib has undefined symbols"; fi
GOT_EXP="$(nm -gU "$LIB" | awk '{print $3}' | grep -v dyld_stub_binder | LC_ALL=C sort | tr '\n' ' ')"
TBD_EXP="$(sed -n '/symbols:/,/\]/p' "$LIBSYS_DIR/libSystem_i386.tbd" | tr -d ' \n' | sed 's/symbols:\[//; s/\]//' | tr ',' '\n' | LC_ALL=C sort | tr '\n' ' ')"
[ "$GOT_EXP" = "$TBD_EXP" ] || fail "libSystem_i386.tbd mismatch"
! nm -gU "$LIB" | awk '{print $3}' | grep -qx '_sched_yield' || fail "_sched_yield must not be exported on i386"
echo "  ok: built i386 libSystem.B.dylib (nm -u empty, tbd parity exact, no _sched_yield)"

clang -target i386-apple-macos10.6 -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector \
	-fPIC -c "$HERE/i386guest/mach_test.c" -o "$OUT/mach_test.o"
"$LD64" -arch i386 -macosx_version_min 10.6 -e _main -bind_at_load -headerpad 0x1000 \
	-o "$OUT/mach_test" "$OUT/mach_test.o" "$LIB"

# Host D0 reference for mach_timebase_info() numer/denom and mach_absolute_time() high word.
cat > "$OUT/tb_ref.c" <<'EOF'
#include <mach/mach_time.h>
#include <stdint.h>
#include <stdio.h>
int main(void) {
	mach_timebase_info_data_t tb = {0, 0};
	if (mach_timebase_info(&tb) != 0) return 1;
	uint64_t t = mach_absolute_time();
	printf("tb_numer=%u\ntb_denom=%u\ntb_hi=%u\n", tb.numer, tb.denom, (uint32_t)(t >> 32));
	return 0;
}
EOF
clang -arch arm64 -O2 -Wall -Wextra -Werror "$OUT/tb_ref.c" -o "$OUT/tb_ref"
"$OUT/tb_ref" > "$OUT/tb_ref.out"
REF_NUMER="$(sed -n 's/^tb_numer=//p' "$OUT/tb_ref.out")"
REF_DENOM="$(sed -n 's/^tb_denom=//p' "$OUT/tb_ref.out")"
REF_HI="$(sed -n 's/^tb_hi=//p' "$OUT/tb_ref.out")"

rc=0
perl -e 'alarm 20; exec @ARGV' "$HOST" --mode i386 --libsystem "$LIB" "$OUT/mach_test" "$REF_HI" > "$OUT/gst.out" 2> "$OUT/gst.err" || rc=$?
if [ "$rc" != 0 ]; then
	echo "FAIL: mach_test rc=$rc"
	cat "$OUT/gst.out"
	tail -5 "$OUT/gst.err"
	exit 4
fi
grep -q '^fex_host: host arch=arm64 rosetta_translated=0$' "$OUT/gst.err" || fail "not native arm64"
for k in task_ok port_ok desc_ok vm_ok mig_ok swtch_ok sem_ok timebase_ok abs_ok clock_ok; do
	grep -qx "$k=1" "$OUT/gst.out" || fail "missing $k=1 in guest output"
done
GST_NUMER="$(sed -n 's/^tb_numer=//p' "$OUT/gst.out")"
GST_DENOM="$(sed -n 's/^tb_denom=//p' "$OUT/gst.out")"
[ "$GST_NUMER" = "$REF_NUMER" ] && [ "$GST_DENOM" = "$REF_DENOM" ] || fail "D0 timebase mismatch: guest=$GST_NUMER/$GST_DENOM host=$REF_NUMER/$REF_DENOM"
echo "  ok: mach_test passed (all 10 checks = 1, D0 timebase=$GST_NUMER/$GST_DENOM, native arm64)"

# Negative gate checks: x86_64 int $0x81 stays #GP (trap 13); i386 int $0x80 with eax=-26 stays refused.
python3 - "$OUT/neg/x_int81.bin" "$OUT/neg/i_int80_neg.bin" <<'PY'
import struct, sys
open(sys.argv[1], "wb").write(b"\xCD\x81".ljust(32, b"\xCC"))
code = b"\xB8\xE6\xFF\xFF\xFF\xCD\x80\x0F\x0B"
base, code_off = 0x1000, 0x200
def seg(name, vmaddr, vmsize, foff, fsz, maxp, initp):
    return struct.pack("<II16s8I", 1, 56, name.ljust(16, b"\0"), vmaddr, vmsize, foff, fsz, maxp, initp, 0, 0)
cmds = (seg(b"__PAGEZERO", 0, 0x1000, 0, 0, 0, 0)
        + seg(b"__TEXT", base, 0x1000, 0, 0x1000, 7, 5)
        + struct.pack("<IIII16I", 5, 80, 1, 16, *([0] * 10 + [base + code_off] + [0] * 5)))
hdr = struct.pack("<7I", 0xFEEDFACE, 7, 3, 2, 3, len(cmds), 1)
img = (hdr + cmds).ljust(code_off, b"\0") + code.ljust(0x1000 - code_off, b"\xCC")
open(sys.argv[2], "wb").write(img)
PY
rc=0; perl -e 'alarm 20; exec @ARGV' "$HOST" --mode x86_64 "$OUT/neg/x_int81.bin" > "$OUT/neg/x81.out" 2> "$OUT/neg/x81.err" || rc=$?
{ [ "$rc" = 70 ] && grep -q "guest exception: trap 13" "$OUT/neg/x81.err"; } || fail "x86_64 int 0x81: rc=$rc $(tail -2 "$OUT/neg/x81.err")"
rc=0; perl -e 'alarm 20; exec @ARGV' "$HOST" --mode i386 "$OUT/neg/i_int80_neg.bin" > "$OUT/neg/i80.out" 2> "$OUT/neg/i80.err" || rc=$?
{ [ "$rc" = 70 ] && grep -q "unsupported guest syscall 0xffffffe6 " "$OUT/neg/i80.err"; } || fail "i386 int 0x80 -26: rc=$rc $(tail -2 "$OUT/neg/i80.err")"
echo "  ok: negative gates passed (x86_64 int 0x81 -> trap 13, i386 int 0x80 -26 -> refused)"

# 6 fast fex_host.cpp mutation probes asserting distinct non-70 exit codes and failing keys.
mut_probe() { # NAME WANT_RC WANT_ZERO_KEY PY_SUB
	local name="$1" want_rc="$2" want_key="$3" py="$4" src="$OUT/fex_host_$1.cpp" bin="$OUT/fex_host_$1" rc=0
	cp "$FEX_DIR/fex_host.cpp" "$src"
	python3 -c "$py" "$src"
	cmp -s "$FEX_DIR/fex_host.cpp" "$src" && { echo "FAIL: mutation $name changed nothing"; exit 6; }
	# shellcheck disable=SC2086
	eval c++ "$FLAGS" -I'"$FEX_DIR"' -I'"$MLDR"' -Wno-unused-parameter -fno-color-diagnostics \
		-o '"$bin"' '"$src"' '"$OUT/host/macho_map.o"' '"$OUT/host/gmem.o"' \
		'"$OUT/host/binder.o"' '"$OUT/host/guest_sys.o"' '"$OUT/host/winalloc.o"' $LIBS 2>"$bin.log" || { cat "$bin.log"; exit 6; }
	codesign -s - -f "$bin" 2>/dev/null
	perl -e 'alarm 20; exec @ARGV' "$bin" --mode i386 --libsystem "$LIB" "$OUT/mach_test" "$REF_HI" > "$OUT/m_$name.out" 2> "$OUT/m_$name.err" || rc=$?
	if [ "$rc" != "$want_rc" ] || ! grep -qx "$want_key=0" "$OUT/m_$name.out"; then
		echo "FAIL: mutation $name got rc=$rc (want $want_rc, $want_key=0)"
		cat "$OUT/m_$name.out"
		tail -3 "$OUT/m_$name.err"
		exit 6
	fi
	echo "  ok: mutation '$name' caught (rc=$rc, $want_key=0)"
}

mut_probe mach_abs_drop_edx 10 abs_ok \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("if (trap_no == kTrapMachAbsTime) s.gregs[FEXCore::X86State::REG_RDX] = static_cast<uint32_t>(ret >> 32);", "/* mutated: drop edx */", 1); assert s1!=s; p.write_text(s1)'

mut_probe mach_msg_allow_ool 11 desc_ok \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("if (buf[off + 11] != MACH_MSG_PORT_DESCRIPTOR)", "if (0)", 1); assert s1!=s; p.write_text(s1)'

mut_probe mig_wrong_bad_id 12 mig_ok \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("kMigErrBadId = -303;", "kMigErrBadId = -302;", 1); assert s1!=s; p.write_text(s1)'

mut_probe vm_alloc_skip_write 13 vm_ok \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("!write_guest_mem(args[1], &out, 4)", "false /* mutated: skip out addr */", 1); assert s1!=s; p.write_text(s1)'

mut_probe timebase_wrong_numer 14 timebase_ok \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("if (kr == KERN_SUCCESS) write_guest_mem(args[0], &tb, sizeof tb);", "if (kr == KERN_SUCCESS) { tb.numer = 0; write_guest_mem(args[0], &tb, sizeof tb); }", 1); assert s1!=s; p.write_text(s1)'

mut_probe clock_drop_timespec 18 clock_ok \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("reply_mig_scalar(msg_addr, h, kr, &mts, sizeof mts)", "reply_mig_scalar(msg_addr, h, kr, nullptr, 0)", 1); assert s1!=s; p.write_text(s1)'

echo "fex_i386_mach OK"
