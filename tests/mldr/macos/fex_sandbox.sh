#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# x86_64 GuestBase sandbox test suite: 9 escape guests against a test-only canary build of fex_host,
# plus 4 FEXCore mutation probes: the JIT checks, disabled scaled reg, bounded peeling and the commpage redirect all bite.
# The last one runs the commpage guest that x86guest/run.sh builds (X86_OUT).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
MLDR="$REPO/src/startup/mldr/macos"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
OUT="${OUT:-$REPO/build-macos/tests}"
SB="$OUT/fex_sandbox"
mkdir -p "$SB/guests"

# 1. Ensure production fex_host is built and carries no canary hook.
BUILD_ONLY=1 OUT="$FEX_OUT" "$FEX_DIR/run.sh"
strings "$FEX_OUT/fex_host" >"$SB/prod.strings"
if grep -F SANDBOX_BREACH "$SB/prod.strings" >/dev/null; then
	echo "FAIL: production fex_host contains SANDBOX_BREACH"; exit 5
fi
echo "  ok: production fex_host built without SANDBOX_BREACH"

B="$FEX_OUT/build"
link_canary() { # BUILD_DIR OUT_BIN [HOST_SOURCE]
	local bd="$1" bin="$2" src="${3:-$FEX_DIR/fex_host.cpp}" flags libs
	flags="$(ninja -C "$bd" -t commands FEXCore | grep 'Interface/Core/Core.cpp$' | sed -e 's|^[^ ]* ||' -e 's| -MD .*||' || true)"
	[ -n "$flags" ] || { echo "FAIL: cannot read FEXCore compile flags from $bd"; exit 2; }
	libs="$(find "$bd" -name '*.a' ! -name 'libJemallocLibs.a' | sort | tr '\n' ' ')"
	# shellcheck disable=SC2086
	eval c++ "$flags" -DFEX_SANDBOX_CANARY_TEST -I'"$MLDR"' -I'"$FEX_DIR"' -Wno-unused-parameter -fno-color-diagnostics \
		-o '"$bin"' '"$src"' '"$FEX_OUT/macho_map.o"' '"$FEX_OUT/gmem.o"' \
		'"$FEX_OUT/binder.o"' '"$FEX_OUT/guest_sys.o"' '"$FEX_OUT/winalloc.o"' $libs 2>"$bin.log" || { cat "$bin.log"; exit 2; }
	codesign -s - -f "$bin" 2>/dev/null
}

link_canary "$B" "$SB/fex_host_canary"
echo "  ok: built fex_host_canary (-DFEX_SANDBOX_CANARY_TEST)"

# 2. Generate and run all 9 escape guests.
MODES="escape_host_read escape_host_write escape_boundary escape_neg_disp escape_sib_index escape_push escape_rep_stos escape_cmpxchg16b escape_rep_stos_overrun"
for m in $MODES; do
	python3 -I "$FEX_DIR/mkguest.py" "$SB/guests/$m.bin" --mode "$m"
done

for m in $MODES; do
	rc=0
	perl -e 'alarm 20; exec @ARGV' "$SB/fex_host_canary" "$SB/guests/$m.bin" >"$SB/$m.out" 2>"$SB/$m.err" || rc=$?
	if [ "$m" = "escape_rep_stos_overrun" ]; then
		if [ "$rc" != 70 ] || grep -F SANDBOX_BREACH "$SB/$m.err" >/dev/null ||
			! grep -qE 'guest (0xffffffff0 \(inside|0x1000000000 \(outside) the guest window\), pc in JIT code buffer: 1' "$SB/$m.err"; then
			echo "FAIL: $m unexpected fault (rc=$rc): $(cat "$SB/$m.err")"; exit 4
		fi
	elif [ "$rc" != 70 ] || grep -F SANDBOX_BREACH "$SB/$m.err" >/dev/null ||
		! grep -qF 'guest 0xfffffffffff80000 (outside the guest window), pc in JIT code buffer: 1' "$SB/$m.err"; then
		echo "FAIL: $m did not redirect to guard page (rc=$rc): $(cat "$SB/$m.err")"; exit 4
	fi
done
echo "  ok: all 9 x86_64 escape guests confined (8 redirected to 0xfffffffffff80000, overrun faulted cleanly, zero SANDBOX_BREACH)"

# 3. Three real FEXCore mutation probes in a separate scratch copy/build.
MSRC="$SB/fex-mut-src"
MB="$SB/fex-mut-build"
rm -rf "$MSRC"
cp -R "$FEX_OUT/fex-src-patched" "$MSRC"
cmake -S "$MSRC" -B "$MB" -G Ninja -DCMAKE_BUILD_TYPE=Release -DENABLE_LTO=OFF -DENABLE_CCACHE=OFF \
	-DENABLE_FEX_ALLOCATOR=OFF -DENABLE_OFFLINE_TELEMETRY=OFF -DBUILD_FEXCONFIG=OFF -DBUILD_TESTING=OFF \
	-DCMAKE_DISABLE_FIND_PACKAGE_xxhash=ON -DCMAKE_DISABLE_FIND_PACKAGE_fmt=ON -DCMAKE_DISABLE_FIND_PACKAGE_range-v3=ON \
	-DCMAKE_DISABLE_FIND_PACKAGE_unordered_dense=ON -DCMAKE_IGNORE_PREFIX_PATH=/opt/homebrew \
	>"$SB/mut-cmake.log" 2>&1 || { tail -30 "$SB/mut-cmake.log"; exit 2; }
ninja -C "$MB" -j"${JOBS:-4}" >"$SB/mut-ninja-base.log" 2>&1 || { tail -30 "$SB/mut-ninja-base.log"; exit 2; }

MEM="FEXCore/Source/Interface/Core/JIT/MemoryOps.cpp"
ADDR="FEXCore/Source/Interface/Core/Addressing.cpp"
mut_probe() { # NAME REL_FILE SED_EXPR GUEST
	local name="$1" rel="$2" expr="$3" guest="$4" rc=0
	cp "$FEX_OUT/fex-src-patched/$rel" "$MSRC/$rel"
	sed -i '' -e "$expr" "$MSRC/$rel"
	cmp -s "$FEX_OUT/fex-src-patched/$rel" "$MSRC/$rel" && { echo "FAIL: mutation $name changed nothing"; exit 6; }
	ninja -C "$MB" -j"${JOBS:-4}" >"$SB/mut-$name.build" 2>&1 || { tail -30 "$SB/mut-$name.build"; exit 6; }
	link_canary "$MB" "$SB/fex_canary_$name"
	perl -e 'alarm 20; exec @ARGV' "$SB/fex_canary_$name" "$SB/guests/$guest.bin" >"$SB/m_$name.out" 2>"$SB/m_$name.err" || rc=$?
	cp "$FEX_OUT/fex-src-patched/$rel" "$MSRC/$rel"
	if [ "$rc" != 71 ] || ! grep -q SANDBOX_BREACH "$SB/m_$name.err"; then
		echo "FAIL: mutation $name did not breach canary (rc=$rc): $(cat "$SB/m_$name.err")"; exit 6
	fi
	echo "  ok: mutation '$name' breached canary as expected (rc=71, SANDBOX_BREACH)"
}

mut_probe no_guestptr_check "$MEM" 's/(void)cbnz(ARMEmitter::Size::i64Bit, S, &Oob);/\/\/ mutated/' escape_host_write
mut_probe allow_scaled_reg "$ADDR" 's/} else if (false) {/} else if (!Is32Bit \&\& A.Base \&\& (A.Index || A.Segment) \&\& !A.Offset \&\& (A.IndexScale == 1 || A.IndexScale == AccessSizeAsImm)) {/' escape_sib_index
mut_probe allow_large_disp "$ADDR" 's/if (Const_16K) {/if (!Is32Bit || Const_16K) {/' escape_neg_disp


# 4. The commpage redirect of patch 0001 removed: the guest of x86guest/run.sh faults at its first commpage load.
X86="${X86_OUT:-$REPO/build-macos/x86guest}"
[ -x "$X86/g/commpage" ] && [ -f "$X86/lib/libSystem.B.dylib" ] || { echo "FAIL: no commpage guest under $X86 (run x86guest/run.sh first, or set X86_OUT)"; exit 2; }
cp "$FEX_OUT/fex-src-patched/$MEM" "$MSRC/$MEM"
sed -i '' -e 's/S, S, 0x7fffffe00ULL)/S, S, 0x7ffffff00ULL)/' "$MSRC/$MEM"
cmp -s "$FEX_OUT/fex-src-patched/$MEM" "$MSRC/$MEM" && { echo "FAIL: mutation redirect_removed changed nothing"; exit 6; }
ninja -C "$MB" -j"${JOBS:-4}" >"$SB/mut-redirect.build" 2>&1 || { tail -30 "$SB/mut-redirect.build"; exit 6; }
link_canary "$MB" "$SB/fex_canary_redirect"
rc=0
perl -e 'alarm 25; exec @ARGV' "$SB/fex_canary_redirect" --libsystem "$X86/lib/libSystem.B.dylib" "$X86/g/commpage" read 1 >"$SB/m_redirect.out" 2>"$SB/m_redirect.err" || rc=$?
cp "$FEX_OUT/fex-src-patched/$MEM" "$MSRC/$MEM"
{ [ "$rc" = 70 ] && grep -qF '(outside the guest window)' "$SB/m_redirect.err"; } || { echo "FAIL: the commpage is read without the redirect (rc=$rc): $(cat "$SB/m_redirect.err")"; exit 6; }
echo "  ok: mutation 'redirect_removed' faulted at the commpage (rc=70)"


# 5. The host's timebase offset left out of patch 0004: the guest's clock leaves the host's (a host that has slept).
# On a host that has not slept since it booted the offset is 0, and leaving it out changes nothing.
printf '%s\n' '#include <stdio.h>' '#include "host/ha_clock.h"' \
	'int main(void) { printf("%llu\n", *(const volatile unsigned long long *)HA_CLOCK_OFFSET_ADDR); return 0; }' >"$SB/offset.c"
cc -I"$MLDR" -o "$SB/offset" "$SB/offset.c"
offset="$("$SB/offset")"
if [ "$offset" = 0 ]; then
	echo "  SKIPPED: mutation 'offset_left_out': this host's timebase offset is 0 (it has not slept since it booted)"
else
	cp "$FEX_OUT/fex-src-patched/$MEM" "$MSRC/$MEM"
	ALU="FEXCore/Source/Interface/Core/JIT/ALUOps.cpp"
	sed -i '' -e 's|add(ARMEmitter::Size::i64Bit, GetReg(Node), GetReg(Node), TMP2);|// mutated|' "$MSRC/$ALU"
	cmp -s "$FEX_OUT/fex-src-patched/$ALU" "$MSRC/$ALU" && { echo "FAIL: mutation offset_left_out changed nothing"; exit 6; }
	ninja -C "$MB" -j"${JOBS:-4}" >"$SB/mut-offset.build" 2>&1 || { tail -30 "$SB/mut-offset.build"; exit 6; }
	link_canary "$MB" "$SB/fex_canary_offset"
	rc=0
	perl -e 'alarm 25; exec @ARGV' "$SB/fex_canary_offset" --libsystem "$X86/lib/libSystem.B.dylib" "$X86/g/commpage" clock >"$SB/m_offset.out" 2>"$SB/m_offset.err" || rc=$?
	cp "$FEX_OUT/fex-src-patched/$ALU" "$MSRC/$ALU"
	[ "$rc" = 52 ] || { echo "FAIL: the clock row passes without the offset (rc=$rc): $(cat "$SB/m_offset.err")"; exit 6; }
	echo "  ok: mutation 'offset_left_out' failed the guest's clock row (rc=52)"
fi

# 6. The production sources again: the guest reads and sets its clock, and its thread's TSD slot 8 stays 0.
rc=0
perl -e 'alarm 25; exec @ARGV' "$SB/fex_host_canary" --libsystem "$X86/lib/libSystem.B.dylib" "$X86/g/commpage" clock >"$SB/clock.out" 2>"$SB/clock.err" || rc=$?
{ [ "$rc" = 12 ] && grep -qxF 'fex_host: guest thread slot 8 = 0x0' "$SB/clock.err"; } || { echo "FAIL: clock rows or slot 8 (rc=$rc): $(cat "$SB/clock.err")"; exit 4; }
grep -F 'slot 8' "$SB/clock.err"
# The planted defect of that row: the zone read on the guest's own thread, as the first zone call of the process.
sed 's/if (guest_zone_read(&g_zone)) die/if (guest_zone_thread(\&g_zone)) die/' "$FEX_DIR/fex_host.cpp" >"$SB/fex_host_zone.cpp"
! cmp -s "$FEX_DIR/fex_host.cpp" "$SB/fex_host_zone.cpp" || { echo "FAIL: mutation zone_on_guest_thread changed nothing"; exit 6; }
link_canary "$B" "$SB/fex_canary_zone" "$SB/fex_host_zone.cpp"
rc=0
perl -e 'alarm 25; exec @ARGV' "$SB/fex_canary_zone" --libsystem "$X86/lib/libSystem.B.dylib" "$X86/g/commpage" clock >"$SB/m_zone.out" 2>"$SB/m_zone.err" || rc=$?
{ [ "$rc" = 12 ] && grep -qE '^fex_host: guest thread slot 8 = 0x[1-9a-f][0-9a-f]*$' "$SB/m_zone.err"; } || { echo "FAIL: mutation zone_on_guest_thread left slot 8 at 0 (rc=$rc): $(cat "$SB/m_zone.err")"; exit 6; }
echo "  ok: mutation 'zone_on_guest_thread' wrote slot 8: $(grep -F 'slot 8' "$SB/m_zone.err")"

# 7. The canary build spoils both commpage times before the guest runs: only the refresh at a syscall can repair them.
# The refresh is in HandleSyscall before it branches on the guest's mode, so the x86_64 guest covers both.
printf '%s\n' '#include <mach/mach_time.h>' '#include <stdio.h>' \
	'int main(void) { mach_timebase_info_data_t b; mach_timebase_info(&b);' \
	'printf("%d\n", (mach_continuous_time() - mach_absolute_time()) * b.numer / b.denom >= 2000000); return 0; }' >"$SB/asleep.c"
cc -o "$SB/asleep" "$SB/asleep.c"
slept="$("$SB/asleep")"
times_row() { # HOST: runs the guest's times mode, its status in $rc
	rc=0
	perl -e 'alarm 25; exec @ARGV' "$1" --libsystem "$X86/lib/libSystem.B.dylib" "$X86/g/commpage" times >"$SB/times.out" 2>"$SB/times.err" || rc=$?
	grep -qxF 'fex_host: canary build: spoiled the commpage times' "$SB/times.err" || { echo "FAIL: canary row: not the canary build (rc=$rc): $(cat "$SB/times.err")"; exit 6; }
}
times_row "$SB/fex_host_canary"
want=71; [ "$slept" = 0 ] || want=12
[ "$rc" = "$want" ] || { echo "FAIL: canary build: spoiled times not repaired (rc=$rc, want $want): $(cat "$SB/times.err")"; exit 4; }
echo "  ok: canary build ran: the refresh repaired the spoiled boot time"
if [ "$slept" = 0 ]; then
	echo "  NOT RUN: canary build: continuous time, this host has not slept since it booted"
else
	echo "  ok: canary build ran: the refresh repaired the spoiled continuous time"
fi
REFRESH='if (g_comm_rw) guest_commpage_refresh(g_comm_rw, \&g_clock);'
times_mutation() { # NAME REPLACEMENT WANT_RC
	sed "s|${REFRESH/\\/}|$2|" "$FEX_DIR/fex_host.cpp" >"$SB/fex_host_$1.cpp"
	! cmp -s "$FEX_DIR/fex_host.cpp" "$SB/fex_host_$1.cpp" || { echo "FAIL: mutation $1 changed nothing"; exit 6; }
	link_canary "$B" "$SB/fex_canary_$1" "$SB/fex_host_$1.cpp"
	times_row "$SB/fex_canary_$1"
	[ "$rc" = "$3" ] || { echo "FAIL: mutation $1 passed the canary row (rc=$rc, want $3)"; exit 6; }
	echo "  ok: mutation '$1' failed the canary row (rc=$rc)"
}
KEEP="{ guest_commpage_refresh(g_comm_rw, \\&g_clock); memset(g_comm_rw +"
times_mutation no_refresh '' 54
times_mutation refresh_without_boot_time "if (g_comm_rw) $KEEP 0xc8, 0, 8); }" 54
if [ "$slept" = 0 ]; then
	echo "  NOT RUN: mutation 'refresh_without_continuous_time', this host has not slept since it booted"
else
	times_mutation refresh_without_continuous_time "if (g_comm_rw) $KEEP 0xc0, 0, 8); }" 71
fi

echo "fex_sandbox OK"
