#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Thread tests of the macOS FEX harness: FEXCore with many threads, the emulated atomics, and the fault paths of fex_host.
# Env: OUT (default build-macos/mt), FEX_OUT (FEXCore build), MLDR_DIR. mt_probes.py sets MT_SRC, MT_HOST_SRC and
# MT_EMU_DIR (mutated copies of fex_mt_test.cpp, fex_host.cpp and the directory of fex_mem_emu.h), MT_BUILD_ONLY=1,
# MT_NO_BUILD=1 (run the cases against what is already in OUT) and MT_ONLY='case|case' (run those cases only). The i386 guest needs LD64, as fex_i386_mach.sh does.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/mt}"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
MLDR="${MLDR_DIR:-$REPO/src/startup/mldr/macos}"
EMU_DIR="${MT_EMU_DIR:-$FEX_DIR}"
HOST_SRC="${MT_HOST_SRC:-$FEX_DIR/fex_host.cpp}"
LD64="${LD64:-$REPO/build-macos/toolchain/prefix/bin/powerpc-apple-darwin8-ld}"
export LD64
. "$REPO/src/startup/mldr/macos/host/host_arch.sh"
require_host_arch arm64 "FEX is arm64-host only"
mkdir -p "$OUT/fexmt" "$OUT/atomics" "$OUT/host" "$OUT/unmix" "$OUT/unpinned" "$OUT/hooks" "$OUT/g/tbd" "$OUT/g32"

build() {
# run.sh links any harness source against FEXCore with the flags FEXCore was built with
env BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$OUT/fexmt" FEX_HOST_SRC="${MT_SRC:-$FEX_DIR/fex_mt_test.cpp}" \
	JOBS="${JOBS:-4}" "$FEX_DIR/run.sh" >"$OUT/fexmt/build.log" 2>&1 || { tail -30 "$OUT/fexmt/build.log"; exit 1; }
mv "$OUT/fexmt/fex_host" "$OUT/fexmt/fex_mt_test"

clang -arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-builtin -fno-stack-protector -ffreestanding -I"$MLDR" -c "$MLDR/gmem.c" -o "$OUT/atomics/gmem.o"
# the header under test is the one beside the copied source, so a mutant of it is picked up
cp "$FEX_DIR/fex_atomics_test.cpp" "$EMU_DIR/fex_mem_emu.h" "$OUT/atomics/"
clang++ -std=c++20 -arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -I"$MLDR" "$OUT/atomics/fex_atomics_test.cpp" "$OUT/atomics/gmem.o" -o "$OUT/atomics/fex_atomics_test"

# fex_host, and a copy whose fault handler first makes a mixed page whole, as another thread could between fault and handler
host_build() { # outdir source
	cp "$2" "$1/fex_host.cpp"
	cp "$EMU_DIR/fex_mem_emu.h" "$1/"
	env BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$1" MLDR_DIR="${3:-$MLDR}" FEX_HOST_SRC="$1/fex_host.cpp" JOBS="${JOBS:-4}" "$FEX_DIR/run.sh" >"$1/build.log" 2>&1 ||
		{ tail -30 "$1/build.log"; exit 1; }
}
host_build "$OUT/host" "$HOST_SRC"
hook='{ const uint64_t a = reinterpret_cast<uint64_t>(si->si_addr), h = a \& ~(uint64_t)(GMEM_HOST_PAGE - 1); unsigned u = 0, i = 0;'
hook="$hook"' if (g_macho \&\& gmem_host_prot(a, \&u, \&i) == 0 \&\& u != i) for (uint64_t p = h; p < h + GMEM_HOST_PAGE; p += GMEM_PAGE)'
hook="$hook"' if (gmem_query(p) >= 0) gmem_protect(p, GMEM_PAGE, 3); }'
sed "s/^\(  auto\* ctx = static_cast<ucontext_t\*>(uc);\)\$/\1 $hook/" "$HOST_SRC" >"$OUT/unmix/hooked.cpp"
! cmp -s "$OUT/unmix/hooked.cpp" "$HOST_SRC" || { echo "FAIL: the fault hook did not apply"; exit 1; }
host_build "$OUT/unmix" "$OUT/unmix/hooked.cpp"

# a copy whose write_guest_mem takes no pin, so that host code faults on a mixed page
sed 's/^  GuestMemAccess ma(g, n, GMEM_PROT_WRITE);$/  GuestMemAccess ma(g, 0, GMEM_PROT_WRITE);/' "$HOST_SRC" >"$OUT/unpinned/hooked.cpp"
! cmp -s "$OUT/unpinned/hooked.cpp" "$HOST_SRC" || { echo "FAIL: the unpinned write did not apply"; exit 1; }
host_build "$OUT/unpinned" "$OUT/unpinned/hooked.cpp"

# a copy with a host thread in the role of the other guest threads (mt_hooks.inc)
cp "$HERE/mt_hooks.inc" "$OUT/hooks/"
sed -e 's/^SysResult bsd_call(.*/#include "mt_hooks.inc"\
&/' \
	-e 's/const int e = guest_sys_vm_free(&g_sys, args\[1\], rlen);/const int e = mt_unmap(args[1], rlen);/' \
	-e 's/^  g_sys.invalidate = fex_invalidate;$/  g_sys.invalidate = mt_invalidate;/' \
	-e 's/^    if (ha_fault_status(ctx) == HA_FAULT_ALIGN) {$/&\
      mt_other_thread(ctx, pc);/' \
	-e 's/^  auto\* ctx = static_cast<ucontext_t\*>(uc);$/& mt_note(reinterpret_cast<uint64_t>(si->si_addr));/' \
	-e 's/^  if (gmem_set_strict(1) < 0) die(.*/&\
  mt_start();/' \
	-e 's/^  if ((option \& MACH_RCV_MSG) \&\& kr == KERN_SUCCESS) {$/  mt_after_rcv(option, msg_addr, kr);\
&/' \
	-e 's/^  if (!write_guest_mem(args\[1\], \&out, 4)) {.*/  mt_before_copyout(args[1]);\
&/' \
	-e 's/^      if (!write_guest_mem(args\[2\], \&v, 4)) {.*/      mt_before_copyout(args[2]);\
&/' "$HOST_SRC" >"$OUT/hooks/hooked.cpp"
[ "$(grep -cE 'mt_hooks\.inc|mt_note\(|^  mt_start\(\);$|mt_after_rcv\(|mt_before_copyout\(|mt_unmap\(|= mt_invalidate;|mt_other_thread\(' "$OUT/hooks/hooked.cpp")" = 9 ] || { echo "FAIL: the thread hooks did not apply"; exit 1; }
# a change to no access is reported as half done
rm -rf "$OUT/hooks/mldr"
cp -R "$MLDR" "$OUT/hooks/mldr"
sed 's/^\(\tlong r = gmem_protect((uint64_t)gs->win + addr,.*\)$/\1\
\tif (r == 0 \&\& !prot \&\& getenv("MT_PROTECT_EIO")) r = GMEM_EIO;/' "$MLDR/guest_sys.c" >"$OUT/hooks/mldr/guest_sys.c"
! cmp -s "$OUT/hooks/mldr/guest_sys.c" "$MLDR/guest_sys.c" || { echo "FAIL: the half-done mprotect did not apply"; exit 1; }
host_build "$OUT/hooks" "$OUT/hooks/hooked.cpp" "$OUT/hooks/mldr"

"$MLDR/libsystem/build.sh" "$MLDR/libsystem" "$OUT/g" x86_64 >"$OUT/g/build.log" 2>&1 || { cat "$OUT/g/build.log"; exit 1; }
cp "$MLDR/libsystem/libSystem_x86_64.tbd" "$OUT/g/tbd/libSystem.tbd"
clang -arch x86_64 -O2 -Wall -Wextra -fno-stack-protector -ffreestanding -fno-builtin -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load \
	-L"$OUT/g/tbd" -lSystem "$HERE/x86guest/mt_fault.c" -o "$OUT/g/mt_fault"
codesign -s - -f "$OUT/g/mt_fault" 2>/dev/null

[ -x "$LD64" ] || { echo "FAIL: no cctools-port ld64 at $LD64"; exit 2; }
"$MLDR/libsystem/build.sh" "$MLDR/libsystem" "$OUT/g32" i386 >"$OUT/g32/build.log" 2>&1 || { cat "$OUT/g32/build.log"; exit 1; }
clang -target i386-apple-macos10.6 -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector -fPIC -c "$HERE/i386guest/mt_mach.c" -o "$OUT/g32/mt_mach.o"
"$LD64" -arch i386 -macosx_version_min 10.6 -e _main -bind_at_load -headerpad 0x1000 -o "$OUT/g32/mt_mach" "$OUT/g32/mt_mach.o" "$OUT/g32/libSystem.B.dylib"
}
[ -n "${MT_NO_BUILD:-}" ] || build
[ -z "${MT_BUILD_ONLY:-}" ] || exit 0

fail=0
want() { [ -z "${MT_ONLY:-}" ] || [[ "|$MT_ONLY|" == *"|$1|"* ]]; }
for c in churn inval "chg direct" "chg indirect" "split 0" "split 14" "split 62"; do
	want "$c" || continue
	rc=0; perl -e 'alarm 50; exec @ARGV' "$OUT/fexmt/fex_mt_test" $c >"$OUT/fexmt/case.log" 2>&1 || rc=$?
	if [ "$rc" = 0 ]; then echo "  ok: $c"; else echo "FAIL: $c: rc=$rc $(tail -3 "$OUT/fexmt/case.log")"; fail=1; fi
done
for m in union strict; do
	want "atomics $m" || continue
	rc=0; perl -e 'alarm 150; exec @ARGV' "$OUT/atomics/fex_atomics_test" $m >"$OUT/atomics/case.log" 2>&1 || rc=$?
	if [ "$rc" = 0 ]; then echo "  ok: atomics $m"; else echo "FAIL: atomics $m: rc=$rc $(tail -3 "$OUT/atomics/case.log")"; fail=1; fi
done
guest() { # host mode want-status want-stderr [note]
	local name="$2${5:+ under $5}"
	want "guest $name" || return 0
	rc=0; (cd "$OUT/g" && exec perl -e 'alarm 60; exec @ARGV' "$1/fex_host" --alarm 55 --mode x86_64 --libsystem "$OUT/g/libSystem.B.dylib" "$OUT/g/mt_fault" "$2") >/dev/null 2>"$OUT/g/err" || rc=$?
	if [ "$rc" = "$3" ] && grep -q "$4" "$OUT/g/err"; then echo "  ok: guest $name"; else echo "FAIL: guest $name: rc=$rc (want $3, '$4') $(tail -3 "$OUT/g/err")"; fail=1; fi
}
guest "$OUT/host" split 0 "guest_syscalls="
guest "$OUT/host" split_none 70 "guest memory fault:"
guest "$OUT/host" split_ro 70 "guest memory fault:"
guest "$OUT/unmix" unmix 0 "guest_syscalls="
guest "$OUT/host" trunc_store 70 "guest memory fault:"
guest "$OUT/host" trunc_load 70 "guest memory fault:"
guest "$OUT/host" trunc_split 70 "guest memory fault:"
guest "$OUT/unpinned" hostwrite 70 "guest memory fault:"
for m in prot map; do
	for c in churn_store churn_inc churn_vec; do
		MT_CHURN=$m guest "$OUT/hooks" $c 0 "guest_syscalls=" "$m churn"
	done
done
MT_CHURN=far guest "$OUT/hooks" trunc_store 70 "guest memory fault:" "far churn"
MT_BACKPATCH=1 guest "$OUT/hooks" tso_split 0 "guest_syscalls=" "backpatch"
MT_PROTECT_EIO=1 guest "$OUT/hooks" eio_protect 70 "fex_host:" "half done mprotect"
if want "guest closed_rcv"; then
	rc=0; MT_CLOSE_RCV=1 perl -e 'alarm 60; exec @ARGV' "$OUT/hooks/fex_host" --mode i386 --libsystem "$OUT/g32/libSystem.B.dylib" "$OUT/g32/mt_mach" >/dev/null 2>"$OUT/g32/err" || rc=$?
	if [ "$rc" = 0 ] && grep -q "dropped after the failed copy" "$OUT/g32/err"; then echo "  ok: guest closed_rcv"; else echo "FAIL: guest closed_rcv: rc=$rc $(tail -3 "$OUT/g32/err")"; fail=1; fi
fi
[ "$fail" = 0 ] || exit 1
echo "mt OK"
