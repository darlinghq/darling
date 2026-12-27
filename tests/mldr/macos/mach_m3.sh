#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Mach M3: standalone per-OS trap -47 probe, rt_mach host fallback unit test, and raw/auto/fallback failover under guest dyld + machsrv.
. "$(dirname "$0")/mach_common.sh"
MS="$REPO/src/startup/mldr/macos/machsrv"
DYLD_DIR="$REPO/src/startup/mldr/macos/dyld-port"
DYLD_OUT="${DYLD_OUT:-$REPO/build-macos/dyld/out}"
M3="$OUT/mach_m3"; MO="$M3/srv"; R="$M3/root"
mkdir -p "$MO" "$R/usr/lib" "$R/app"
mach_build

clang -arch "$HOST_ARCH" -O2 -Wall -Werror -I"$MS" "$MS/machsrv_main.c" "$MS/machsrv.c" "$MS/xpc_lookup.c" "$MS/xpc_dict.c" "$MS/proxy.c" -o "$MO/machsrv"

echo "== 1. mach_m3_probe (-O2, 6 trap -47 assumptions incl. negative SIGKILL)"
clang -arch arm64 -O2 -Wall -Wextra -Werror -I"$LIBSYS_DIR" "$HERE/mach_m3_probe.c" -o "$M3/mach_m3_probe"
codesign -s - -f "$M3/mach_m3_probe" 2>/dev/null
bound "$M3/mach_m3_probe"

echo "== 2. rt_mach_unit (-O2, raw -47 + host fallback ops + negative mode checks)"
clang -arch arm64 -O2 -Wall -Wextra -Werror -I"$DYLD_DIR/rt" -c "$DYLD_DIR/rt/rt_mach.c" -o "$M3/rt.o"
clang -arch arm64 -O2 -Wall -Wextra -Werror "$HERE/rt_mach_unit.c" "$M3/rt.o" -o "$M3/rt_mach_unit"
codesign -s - -f "$M3/rt_mach_unit" 2>/dev/null
bound "$M3/rt_mach_unit"
echo "  ok: rt_mach_unit passed (raw + host fallback + exit 70 negatives)"

echo "== 3. launch.o allowlist and rebase-free libSystem"
CF=(-arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
clang "${CF[@]}" -c "$MLDR/macho_map.c" -o "$M3/macho_map.o"
clang "${CF[@]}" -c "$MLDR/gmem.c" -o "$M3/gmem.o"
clang "${CF[@]}" -c "$DYLD_DIR/launch.c" -o "$M3/launch.o"
[ -z "$(nm -u "$M3/gmem.o")" ] && [ -z "$(nm -u "$M3/macho_map.o" | grep -v _gmem_)" ] &&
	[ -z "$(nm -u "$M3/launch.o" | grep -Ev '^(_macho_|_mach_msg$|_mach_msg_overwrite$|_task_get_special_port$|_task_set_special_port$|_semaphore_create$|_semaphore_destroy$|_host_get_special_port$|_host_request_notification$|_mach_port_request_notification$|_mach_make_memory_entry_64$|_thread_policy$|_mach_vm_map$|_mach_vm_remap$|_pthread_create$|_pthread_attr_init$|_pthread_attr_destroy$|_pthread_attr_setstacksize$|_pthread_join$|_pthread_detach$|_pthread_exit$|_pthread_self$|_malloc$|_free$)')" ] ||
	{ echo "FAIL: launch.o undefined symbols"; nm -u "$M3/launch.o"; exit 5; }
clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$M3/macho_map.o" "$M3/gmem.o" "$M3/launch.o" -o "$M3/launch"
codesign -s - -f "$M3/launch" 2>/dev/null

# Scratch launcher with darling_mach_ops stripped (simulates a bare launcher without host fallback).
sed -e 's/"darling_mach_ops=0x"/"darling_no_ops=0x"/' -e 's|#include "../|#include "|g' "$DYLD_DIR/launch.c" > "$M3/launch_no_ops.c"
! cmp -s "$DYLD_DIR/launch.c" "$M3/launch_no_ops.c" || { echo "FAIL: launch_no_ops edit no-op"; exit 6; }
clang "${CF[@]}" -c "$M3/launch_no_ops.c" -o "$M3/launch_no_ops.o"
clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$M3/macho_map.o" "$M3/gmem.o" "$M3/launch_no_ops.o" -o "$M3/launch_no_ops"
codesign -s - -f "$M3/launch_no_ops" 2>/dev/null

if [ ! -x "$DYLD_OUT/dyld" ]; then
	OUT="$DYLD_OUT" env -u EXT "$DYLD_DIR/build.sh" >"$M3/dyld.build" 2>&1 || { tail -20 "$M3/dyld.build"; exit 2; }
fi
cp "$DYLD_OUT/dyld" "$M3/dyld"; codesign -s - -f "$M3/dyld" 2>/dev/null

clang -arch arm64 -O2 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib \
	-Wl,-e,_main -Wl,-no_fixup_chains -L"$MD/tbd" -lSystem -I"$HERE" "$HERE/libsystem_m2_guest.c" -o "$R/app/m2"
codesign -s - -f "$R/app/m2" 2>/dev/null
cp "$MD/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
R="$(cd "$R" && pwd -P)"
[ "$(otool -l "$R/usr/lib/libSystem.B.dylib" | awk '/rebase_size/{print $2}')" = 0 ] || { echo "FAIL: libSystem.B.dylib gained rebase info"; exit 5; }
echo "  ok: launch.o allowlist clean, libSystem.B.dylib rebase_size=0"

DYLD_KVS=(init_task_eq=1 init_bs_nz=1 reg_kr=0 reg_dup_kr=44d lookup_reg_kr=0 lookup_reg_nz=1 ping_send_kr=0 ping_rcv_kr=0 ping_payload=4d325049 denied_kr=44e denied_untouched=1)
run_dyld() { # LAUNCHER ROOT ENV...
	local lbin="$1" root="$2"; shift 2
	rc=0
	env "$@" perl -e 'alarm 30; exec @ARGV' -- "$MO/machsrv" --allowlist "$MS/allowlist.txt" --run "$lbin" --root "$root" "$M3/dyld" "$root/app/m2" dyld >"$M3/d.out" 2>"$M3/d.err" || rc=$?
}
dyld_pass() {
	local lbin="$1" root="$2"; shift 2
	run_dyld "$lbin" "$root" "$@"
	[ "$rc" = 0 ] && want_all "$M3/d.out" "${DYLD_KVS[@]}" >"$M3/d.why"
}

echo "== 4. raw / fallback / bogus modes under guest dyld + machsrv"
dyld_pass "$M3/launch" "$R" GUEST_DARLING_MACH_MSG_MODE=raw || { echo "FAIL: raw rc=$rc $(cat "$M3/d.why" 2>/dev/null) $(tail -3 "$M3/d.err")"; exit 4; }
dyld_pass "$M3/launch" "$R" GUEST_DARLING_MACH_MSG_MODE=fallback || { echo "FAIL: fallback rc=$rc $(cat "$M3/d.why" 2>/dev/null) $(tail -3 "$M3/d.err")"; exit 4; }
run_dyld "$M3/launch" "$R" GUEST_DARLING_MACH_MSG_MODE=bogus
[ "$rc" = 70 ] || { echo "FAIL: bogus mode rc=$rc want 70"; exit 4; }
echo "  ok: raw=0, fallback=0, bogus=70"

echo "== 5. trap -47 drift simulation mutations -> auto failover & raw/bare fail-loud"
prep_mut_root() { # TAG DYLIB
	local tag="$1" dylib="$2" mr="$M3/root_$1"
	mkdir -p "$mr/usr/lib" "$mr/app"
	cp "$dylib" "$mr/usr/lib/libSystem.B.dylib"
	cp "$R/app/m2" "$mr/app/m2"
	echo "$(cd "$mr" && pwd -P)"
}

mach_mutate qcls mach_msg.h 's/#define MACH_CLASS_QUEUE 0x400000000UL/#define MACH_CLASS_QUEUE 0UL/'
RQ="$(prep_mut_root qcls "$MUT")"
run_dyld "$M3/launch" "$RQ" GUEST_DARLING_MACH_MSG_MODE=raw
{ [ "$rc" = 70 ] && grep -q "kern\.osversion=" "$M3/d.err"; } || { echo "FAIL: qcls raw rc=$rc err=$(cat "$M3/d.err")"; exit 6; }
dyld_pass "$M3/launch" "$RQ" && grep -q "switching to launcher host mach_msg fallback" "$M3/d.err" || { echo "FAIL: qcls auto rc=$rc err=$(cat "$M3/d.err")"; exit 6; }
dyld_pass "$M3/launch" "$RQ" GUEST_DARLING_MACH_MSG_MODE=fallback || { echo "FAIL: qcls fallback rc=$rc err=$(cat "$M3/d.err")"; exit 6; }
run_dyld "$M3/launch_no_ops" "$RQ"
{ [ "$rc" = 70 ] && grep -q "kern\.osversion=" "$M3/d.err"; } || { echo "FAIL: qcls launch_no_ops rc=$rc err=$(cat "$M3/d.err")"; exit 6; }
echo "  ok: MACH_CLASS_QUEUE drift caught (raw=70, bare=70) and recovered (auto=0, fallback=0)"

mach_mutate kcls mach_msg.h 's/#define MACH_CLASS_KOBJECT 0x200000000UL/#define MACH_CLASS_KOBJECT 0UL/'
RK="$(prep_mut_root kcls "$MUT")"
run_dyld "$M3/launch" "$RK" GUEST_DARLING_MACH_MSG_MODE=raw
{ [ "$rc" = 70 ] && grep -q "kern\.osversion=" "$M3/d.err"; } || { echo "FAIL: kcls raw rc=$rc err=$(cat "$M3/d.err")"; exit 6; }
dyld_pass "$M3/launch" "$RK" && grep -q "switching to launcher host mach_msg fallback" "$M3/d.err" || { echo "FAIL: kcls auto rc=$rc err=$(cat "$M3/d.err")"; exit 6; }
echo "  ok: MACH_CLASS_KOBJECT drift caught (raw=70) and recovered (auto=0)"

run_dyld "$M3/launch_no_ops" "$R" GUEST_DARLING_MACH_MSG_MODE=fallback
{ [ "$rc" = 70 ] && grep -q "requires valid darling_mach_ops" "$M3/d.err"; } || { echo "FAIL: launch_no_ops fallback rc=$rc err=$(cat "$M3/d.err")"; exit 6; }
echo "  ok: fallback without darling_mach_ops exits 70 loudly"

mach_no_strays
echo "mach_m3 OK"
