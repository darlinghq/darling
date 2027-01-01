#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Mach M3: standalone per-OS trap -47 probe, rt_mach host fallback unit test, and raw/auto/fallback failover under guest dyld + machsrv.
# MACH_DYLD_ONLY=1 (dyld-port/run.sh) runs only the guest dyld + machsrv wiring: no unit probes, no -47 drift mutations.
. "$(dirname "$0")/mach_common.sh"
unset GUEST_DARLING_MACH_MSG_MODE # the "auto" run must not inherit the caller's mode
MS="$REPO/src/startup/mldr/macos/machsrv"
DYLD_DIR="$REPO/src/startup/mldr/macos/dyld-port"
. "$DYLD_DIR/launcher_imports.sh"
DYLD_OUT="${PREBUILT_DYLD_DIR:-${DYLD_OUT:-$REPO/build-macos/dyld/out}}"
. "$(dirname "$0")/need_dyld.sh"
need_dyld "$DYLD_OUT"
M3="$OUT/mach_m3"; MO="$M3/srv"; R="$M3/root"
mkdir -p "$MO" "$R/usr/lib" "$R/app"
mach_build

clang -arch "$HOST_ARCH" -O2 -Wall -Werror -I"$MS" "$MS/machsrv_main.c" "$MS/machsrv.c" "$MS/xpc_lookup.c" "$MS/xpc_dict.c" "$MS/proxy.c" -o "$MO/machsrv"
SRV="$MO/machsrv"

if [ "${MACH_DYLD_ONLY:-0}" != 1 ]; then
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
fi

echo "== 3. launch.o allowlist and rebase-free libSystem"
OUT="$M3/launcher_imports" "$HERE/launcher_imports.sh"
CF=(-arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
clang "${CF[@]}" -c "$MLDR/macho_map.c" -o "$M3/macho_map.o"
clang "${CF[@]}" -c "$MLDR/gmem.c" -o "$M3/gmem.o"
clang "${CF[@]}" -c "$DYLD_DIR/launch.c" -o "$M3/launch.o"
[ -z "$(nm -u "$M3/gmem.o")" ] && [ -z "$(nm -u "$M3/macho_map.o" | grep -v _gmem_)" ] &&
	IMPORTS="$(launcher_extra_imports "$M3/launch.o")" && [ -z "$IMPORTS" ] ||
	{ echo "FAIL: launch.o undefined symbols: ${IMPORTS:-}"; nm -u "$M3/launch.o"; exit 5; }
clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$M3/macho_map.o" "$M3/gmem.o" "$M3/launch.o" -o "$M3/launch"
codesign -s - -f "$M3/launch" 2>/dev/null

# Scratch launcher with darling_mach_ops stripped (simulates a bare launcher without host fallback).
sed -e 's/"darling_mach_ops=0x"/"darling_no_ops=0x"/' -e 's|#include "../|#include "|g' "$DYLD_DIR/launch.c" > "$M3/launch_no_ops.c"
! cmp -s "$DYLD_DIR/launch.c" "$M3/launch_no_ops.c" || { echo "FAIL: launch_no_ops edit no-op"; exit 6; }
clang "${CF[@]}" -c "$M3/launch_no_ops.c" -o "$M3/launch_no_ops.o"
clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$M3/macho_map.o" "$M3/gmem.o" "$M3/launch_no_ops.o" -o "$M3/launch_no_ops"
codesign -s - -f "$M3/launch_no_ops" 2>/dev/null

copy_dyld "$M3/dyld"; codesign -s - -f "$M3/dyld" 2>/dev/null

clang -arch arm64 -O2 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib \
	-Wl,-e,_main -Wl,-no_fixup_chains -L"$MD/tbd" -lSystem -I"$HERE" "$HERE/libsystem_m2_guest.c" -o "$R/app/m2"
codesign -s - -f "$R/app/m2" 2>/dev/null
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$MD/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
R="$(cd "$R" && pwd -P)"
[ "$(otool -l "$R/usr/lib/libSystem.B.dylib" | awk '/rebase_size/{print $2}')" = 0 ] || { echo "FAIL: libSystem.B.dylib gained rebase info"; exit 5; }
echo "  ok: launch.o allowlist clean, libSystem.B.dylib rebase_size=0"

DYLD_KVS=(init_task_eq=1 init_bs_nz=1 reg_kr=0 reg_dup_kr=44d lookup_reg_kr=0 lookup_reg_nz=1 ping_send_kr=0 ping_rcv_kr=0 ping_payload=4d325049 denied_kr=44e denied_untouched=1 allowed_kr=0 allowed_nz=1)
ALLOW="$MS/allowlist.txt"
run_dyld() { # LAUNCHER ROOT ENV...; the guest's alarm is the shorter one, so a hung guest does not outlive machsrv
	local lbin="$1" root="$2"; shift 2
	rc=0
	env "$@" perl -e 'alarm 30; exec @ARGV' -- "$SRV" --allowlist "$ALLOW" --run /usr/bin/perl -e 'alarm 25; exec @ARGV' -- "$lbin" --root "$root" "$M3/dyld" "$root/app/m2" dyld >"$M3/d.out" 2>"$M3/d.err" || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&2; exit 6; }
}
dyld_pass() {
	local lbin="$1" root="$2"; shift 2
	: >"$M3/d.why"
	run_dyld "$lbin" "$root" "$@"
	[ "$rc" = 0 ] || return 1
	want_all "$M3/d.out" "${DYLD_KVS[@]}" >"$M3/d.why" && return 0
	! grep -q allowed_ "$M3/d.why" || echo "(the look-up of com.apple.system.notification_center through machsrv's allowlist)" >>"$M3/d.why"
	return 1
}

echo "== 4. default / raw / fallback / bogus modes under guest dyld + machsrv"
dyld_pass "$M3/launch" "$R" || { echo "FAIL: auto rc=$rc $(cat "$M3/d.why" 2>/dev/null) $(tail -3 "$M3/d.err")"; exit 4; }
dyld_pass "$M3/launch" "$R" GUEST_DARLING_MACH_MSG_MODE=raw || { echo "FAIL: raw rc=$rc $(cat "$M3/d.why" 2>/dev/null) $(tail -3 "$M3/d.err")"; exit 4; }
dyld_pass "$M3/launch" "$R" GUEST_DARLING_MACH_MSG_MODE=fallback || { echo "FAIL: fallback rc=$rc $(cat "$M3/d.why" 2>/dev/null) $(tail -3 "$M3/d.err")"; exit 4; }
run_dyld "$M3/launch" "$R" GUEST_DARLING_MACH_MSG_MODE=bogus
{ [ "$rc" = 70 ] && grep -q "invalid darling_mach_mode" "$M3/d.err"; } || { echo "FAIL: bogus mode rc=$rc want 70: $(tail -3 "$M3/d.err")"; exit 4; }
echo "  ok: auto=0, raw=0, fallback=0, bogus=70"

echo "== 4b. bootstrap wiring mutations under guest dyld + machsrv"
red() { # NAME LINE ROOT: the run must complete and print LINE, the wrong value the mutation causes
	run_dyld "$M3/launch" "$3"
	{ [ "$rc" = 0 ] && grep -qx "$2" "$M3/d.out"; } || { echo "FAIL: $1 mutation: rc=$rc, want $2: $(tail -3 "$M3/d.err")"; exit 6; }
	echo "  ok: $1 mutation caught"
}
: >"$M3/allow.none"
{ cat "$MS/allowlist.txt"; echo com.apple.system.opendirectoryd.api; } >"$M3/allow.more"
ALLOW="$M3/allow.none"; red empty-allowlist allowed_kr=0x000000000000044e "$R"
ALLOW="$M3/allow.more"; red wider-allowlist denied_kr=0x0000000000000000 "$R"
ALLOW="$MS/allowlist.txt"
prep_mut_root() { # TAG DYLIB
	local tag="$1" dylib="$2" mr="$M3/root_$1"
	mkdir -p "$mr/usr/lib" "$mr/app"
	rm -f "$mr/usr/lib/libSystem.B.dylib"; cp "$dylib" "$mr/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
	rm -f "$mr/app/m2"; cp "$R/app/m2" "$mr/app/m2"
	echo "$(cd "$mr" && pwd -P)"
}
mach_mutate m3nobsp libsystem_dyld.c 's/task_get_special_port(mach_task_self_, 4, &bootstrap_port);/(void)0;/'
red no-bootstrap-port init_bs_nz=0x0000000000000000 "$(prep_mut_root nobsp "$MUT")"
mach_mutate m3regid libsystem_bootstrap.c 's/REGISTER_ID = 0x400000cc/REGISTER_ID = 0x400000cf/'
red register-id reg_kr=0x000000000000044e "$(prep_mut_root regid "$MUT")"
# machsrv answers an allowlisted name with its own service port instead of launchd's
rm -rf "$M3/msrc_ownport"; cp -R "$MS" "$M3/msrc_ownport"
sed -i '' 's/? MACH_PORT_NULL : p;/? MACH_PORT_NULL : s->service;/' "$M3/msrc_ownport/proxy.c"
! cmp -s "$MS/proxy.c" "$M3/msrc_ownport/proxy.c" || { echo "FAIL: probe own-port changed nothing"; exit 6; }
clang -arch "$HOST_ARCH" -O2 -Wall -Werror -I"$M3/msrc_ownport" "$M3/msrc_ownport"/{machsrv_main,machsrv,xpc_lookup,xpc_dict,proxy}.c -o "$MO/machsrv_ownport" ||
	{ echo "FAIL: probe own-port did not build (probe error)"; exit 6; }
SRV="$MO/machsrv_ownport"; run_dyld "$M3/launch" "$R"; SRV="$MO/machsrv"
why="$(want_all "$M3/d.out" "${DYLD_KVS[@]}")" || true
{ [ "$rc" = 0 ] && [ "$why" = "missing allowed_nz=1" ]; } || { echo "FAIL: own-port mutation: rc=$rc, '$why', want 'missing allowed_nz=1': $(tail -3 "$M3/d.err")"; exit 6; }
echo "  ok: own-port mutation caught: $why"
if [ "${MACH_DYLD_ONLY:-0}" = 1 ]; then mach_no_strays; echo "mach_m3 OK (dyld wiring only)"; exit 0; fi

echo "== 5. trap -47 drift simulation mutations -> auto failover & raw/bare fail-loud"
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
