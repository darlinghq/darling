#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Mach M2: private libSystem bootstrap_register/check_in/look_up, Mach startup globals under real guest dyld,
# APSL rt_mach mach_msg/mach_msg_overwrite via trap -47, deletion and mutation probes.
. "$(dirname "$0")/mach_common.sh"
MS="$REPO/src/startup/mldr/macos/machsrv"
DYLD_DIR="$REPO/src/startup/mldr/macos/dyld-port"
DYLD_OUT="${PREBUILT_DYLD_DIR:-${DYLD_OUT:-$REPO/build-macos/dyld/out}}"
. "$(dirname "$0")/need_dyld.sh"
need_dyld "$DYLD_OUT"
M2="$OUT/mach_m2"; MO="$M2/srv"; R="$M2/root"
mkdir -p "$MO" "$R/usr/lib" "$R/app"
mach_build

clang -arch "$HOST_ARCH" -O2 -Wall -Werror -I"$MS" "$MS/test/seed_service.c" "$MS/machsrv.c" "$MS/xpc_lookup.c" "$MS/xpc_dict.c" "$MS/proxy.c" -o "$MO/seed_service"
clang -arch "$HOST_ARCH" -O2 -Wall -Werror -I"$MS" "$MS/machsrv_main.c" "$MS/machsrv.c" "$MS/xpc_lookup.c" "$MS/xpc_dict.c" "$MS/proxy.c" -o "$MO/machsrv"

echo "== rt_mach unit (-O2, trap -47)"
test_rt_mach() {
	local src="$1" out="$2" rc=0
	clang -arch arm64 -O2 -Wall -Wextra -Werror -I"$DYLD_DIR/rt" -c "$src" -o "$out.rt.o" || return 2
	clang -arch arm64 -O2 -Wall -Wextra -Werror "$HERE/rt_mach_unit.c" "$out.rt.o" -o "$out" || return 2
	codesign -s - -f "$out" 2>/dev/null
	bound "$out" || rc=$?
	return "$rc"
}
test_rt_mach "$DYLD_DIR/rt/rt_mach.c" "$M2/rt_mach_unit" || { echo "FAIL: rt_mach_unit"; exit 4; }
python3 -I - "$M2/rt_mach_unit.rt.o" <<'PY'
import re, subprocess, sys
out = subprocess.check_output(["otool", "-tV", sys.argv[1]], text=True)
marker = "\n_mach_absolute_time:\n"
if marker not in out:
    raise SystemExit("FAIL: _mach_absolute_time missing in rt_mach_unit.rt.o")
fn = out.split(marker, 1)[1].split("\n_", 1)[0]
if not re.search(r"\bmov\s+[xw]16,\s*#-0x3\b", fn):
    raise SystemExit("FAIL: _mach_absolute_time does not set trap -3:\n" + fn)
if not re.search(r"\bsvc\s+#0x80\b", fn):
    raise SystemExit("FAIL: _mach_absolute_time does not invoke svc #0x80:\n" + fn)
if "cntvct_el0" in fn.lower():
    raise SystemExit("FAIL: _mach_absolute_time reads cntvct_el0:\n" + fn)
PY
echo "  ok: rt_mach_unit (queue loopback, kobject MIG, overwrite in-place + separate rm, mach_absolute_time trap -3)"

mach_guest m2 "$HERE/libsystem_m2_guest.c"
clang -arch arm64 -O2 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib \
	-Wl,-e,_main -Wl,-no_fixup_chains -L"$MD/tbd" -lSystem -I"$HERE" "$HERE/libsystem_m2_guest.c" -o "$R/app/m2"
codesign -s - -f "$R/app/m2" 2>/dev/null
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$MD/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
R="$(cd "$R" && pwd -P)"

if [ ! -x "$DYLD_OUT/test/launch" ]; then
	CF=(-arch "$HOST_ARCH" -O2 -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
	clang "${CF[@]}" -c "$MLDR/macho_map.c" -o "$M2/macho_map.o"
	clang "${CF[@]}" -c "$MLDR/gmem.c" -o "$M2/gmem.o"
	clang "${CF[@]}" -c "$DYLD_DIR/launch.c" -o "$M2/launch.o"
	clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$M2/macho_map.o" "$M2/gmem.o" "$M2/launch.o" -o "$M2/launch"
	codesign -s - -f "$M2/launch" 2>/dev/null
	LAUNCH="$M2/launch"
else
	LAUNCH="$DYLD_OUT/test/launch"
fi
copy_dyld "$M2/dyld"; codesign -s - -f "$M2/dyld" 2>/dev/null

SEED_KVS=(bootstrap_nz=1 reg_kr=0 reg_dup_kr=44d lookup_reg_kr=0 lookup_reg_nz=1 ping_send_kr=0 ping_rcv_kr=0 ping_payload=4d325049
	denied_kr=44e denied_untouched=1 checkin_kr=0 checkin_nz=1 ci_send_kr=0 ci_rcv_kr=0 ci_payload=53454544
	checkin_dup_kr=44f checkin_dup_untouched=1 checkin_unk_kr=44e long_reg_kr=4 empty_reg_kr=4 null_out_kr=4 zero_reg_kr=4)
seed_ok() {
	rc=0
	SEED_ALLOWLIST="$MS/allowlist.txt" bound "$MO/seed_service" darling.m2.seed "$MD/launcher" "$MD/m2" "$1" seed >"$M2/seed.out" 2>"$M2/seed.err" || rc=$?
	[ "$rc" != 137 ] && ! grep -qx "child_exit=137" "$M2/seed.err" || { echo "FAIL: guest killed (rc 137), not a verdict" >&2; exit 6; }
	[ "$rc" = 0 ] && grep -qx "child_exit=0" "$M2/seed.err" && want_all "$M2/seed.out" "${SEED_KVS[@]}" >"$M2/seed.why"
}
echo "== M2 seed_service: register, look_up, check_in, denied allowlist"
seed_ok "$MD/libSystem.B.dylib" || { echo "FAIL: seed rc=$rc $(cat "$M2/seed.why" 2>/dev/null) $(tail -5 "$M2/seed.err")"; exit 4; }
echo "  ok: 22 assertions passed"

DYLD_KVS=(init_task_eq=1 init_bs_nz=1 reg_kr=0 reg_dup_kr=44d lookup_reg_kr=0 lookup_reg_nz=1 ping_send_kr=0 ping_rcv_kr=0 ping_payload=4d325049 denied_kr=44e denied_untouched=1)
dyld_ok() {
	local root="$1"; rc=0
	bound "$MO/machsrv" --allowlist "$MS/allowlist.txt" --run "$LAUNCH" --root "$root" "$M2/dyld" "$root/app/m2" dyld >"$M2/dyld.out" 2>"$M2/dyld.err" || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&2; exit 6; }
	[ "$rc" = 0 ] && want_all "$M2/dyld.out" "${DYLD_KVS[@]}" >"$M2/dyld.why"
}
echo "== M2 under real guest dyld + machsrv"
dyld_ok "$R" || { echo "FAIL: dyld M2 rc=$rc $(cat "$M2/dyld.why" 2>/dev/null) $(tail -5 "$M2/dyld.err")"; exit 4; }
echo "  ok: dyld init_task_eq=1 init_bs_nz=1 register/lookup/echo/allowlist pass under machsrv"

echo "== deletion & mutation probes"
tbd_del_check() {
	local sym="$1" expr="$2"
	mkdir -p "$M2/tbd_del_$sym"
	sed -e "$expr" "$LIBSYS_DIR/libSystem.tbd" >"$M2/tbd_del_$sym/libSystem.tbd"
	! grep -q "_$sym" "$M2/tbd_del_$sym/libSystem.tbd" || { echo "FAIL: tbd del $sym no-op"; exit 6; }
	if clang -arch arm64 -O2 -ffreestanding -fno-builtin -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$M2/tbd_del_$sym" -lSystem -I"$HERE" "$HERE/libsystem_m2_guest.c" -o "$M2/m2_del_$sym" 2>/dev/null; then
		echo "FAIL: guest linked without _$sym"; exit 6
	fi
}
tbd_del_check bootstrap_register 's/_bootstrap_register, //'
tbd_del_check bootstrap_check_in 's/, _bootstrap_check_in//'
echo "  ok: deletion probes (missing _bootstrap_register and _bootstrap_check_in each fail link)"

mach_mutate regid libsystem_bootstrap.c 's/REGISTER_ID = 0x400000cc/REGISTER_ID = 0x400000cf/'
! seed_ok "$MUT" || { echo "FAIL: regid mutation not caught"; exit 6; }
echo "  ok: REGISTER_ID mutation caught"
mach_mutate ciid libsystem_bootstrap.c 's/CHECKIN_ID = 0x400000ce/CHECKIN_ID = 0x400000cf/'
! seed_ok "$MUT" || { echo "FAIL: ciid mutation not caught"; exit 6; }
echo "  ok: CHECKIN_ID mutation caught"
mach_mutate nobsp libsystem_dyld.c 's/task_get_special_port(mach_task_self_, 4, &bootstrap_port);/(void)0;/'
mkdir -p "$M2/mut_root/usr/lib" "$M2/mut_root/app"
rm -f "$M2/mut_root/usr/lib/libSystem.B.dylib"; cp "$MUT" "$M2/mut_root/usr/lib/libSystem.B.dylib"; rm -f "$M2/mut_root/app/m2"; cp "$R/app/m2" "$M2/mut_root/app/m2"
! dyld_ok "$(cd "$M2/mut_root" && pwd -P)" || { echo "FAIL: nobsp mutation not caught"; exit 6; }
echo "  ok: bootstrap_port init mutation caught under dyld"

cp "$DYLD_DIR/rt/rt_mach.c" "$M2/mut_rt_mach.c"
sed -i '' 's/return msg2_trap(m, (unsigned long long)(unsigned)opt | cls, ssz, rsz, rn, to);/return (opt == 0x7fffffff) ? msg2_trap(m, (unsigned long long)(unsigned)opt | cls, ssz, rsz, rn, to) : KR_NOT_SUPPORTED;/' "$M2/mut_rt_mach.c"
! cmp -s "$M2/mut_rt_mach.c" "$DYLD_DIR/rt/rt_mach.c" || { echo "FAIL: rt_mach mut no-op"; exit 6; }
clang -arch arm64 -O2 -Wall -Wextra -Werror -I"$DYLD_DIR/rt" -c "$M2/mut_rt_mach.c" -o "$M2/mut_rt.o" || { echo "FAIL: rt_mach mut compile"; exit 6; }
clang -arch arm64 -O2 -Wall -Wextra -Werror "$HERE/rt_mach_unit.c" "$M2/mut_rt.o" -o "$M2/rt_mach_mut" || { echo "FAIL: rt_mach mut link"; exit 6; }
! bound "$M2/rt_mach_mut" || { echo "FAIL: rt_mach stub mutation not caught"; exit 6; }
echo "  ok: rt_mach mach_msg mutation caught"

cp "$DYLD_DIR/rt/rt_mach.c" "$M2/mut_rt_abs.c"
python3 -I - "$M2/mut_rt_abs.c" <<'PY'
import pathlib, sys
p = pathlib.Path(sys.argv[1])
s = p.read_text()
old = "\treturn (unsigned long long)rt_trap(T_ABSOLUTE_TIME, 0, 0, 0, 0, 0, 0, 0, 0);\n"
new = "\tunsigned long long v;\n\t__asm__ volatile(\"isb\\n\\tmrs %0, cntvct_el0\" : \"=r\"(v));\n\treturn v;\n"
assert s.count(old) == 1
p.write_text(s.replace(old, new, 1))
PY
clang -arch arm64 -O2 -Wall -Wextra -Werror -I"$DYLD_DIR/rt" -c "$M2/mut_rt_abs.c" -o "$M2/mut_rt_abs.o" || { echo "FAIL: rt_mach abs mut compile"; exit 6; }
clang -arch arm64 -O2 -Wall -Wextra -Werror "$HERE/rt_mach_unit.c" "$M2/mut_rt_abs.o" -o "$M2/rt_mach_abs_mut" || { echo "FAIL: rt_mach abs mut link"; exit 6; }
codesign -s - -f "$M2/rt_mach_abs_mut"
has_sleep="$(python3 -I - <<'PY'
import ctypes
class TB(ctypes.Structure):
    _fields_ = [("numer", ctypes.c_uint32), ("denom", ctypes.c_uint32)]
l = ctypes.CDLL("/usr/lib/libSystem.B.dylib")
l.mach_absolute_time.restype = ctypes.c_uint64
l.mach_continuous_time.restype = ctypes.c_uint64
tb = TB()
assert l.mach_timebase_info(ctypes.byref(tb)) == 0 and tb.numer > 0
min_ticks = (5_000_000_000 * tb.denom) // tb.numer
a0 = l.mach_absolute_time()
c = l.mach_continuous_time()
a1 = l.mach_absolute_time()
print(1 if c > a1 and (c - a1) > min_ticks and c > a0 else 0)
PY
)"
mut_rc=0
bound "$M2/rt_mach_abs_mut" || mut_rc=$?
if [ "$has_sleep" = 1 ]; then
	[ "$mut_rc" = 30 ] || { echo "FAIL: rt_mach_abs_cntvct expected rc=30 with host sleep offset, got $mut_rc"; exit 6; }
	echo "  ok: rt_mach mach_absolute_time cntvct_el0 mutation caught (rc=30)"
else
	echo "  warn: host sleep offset <= 5s; rt_mach_abs_cntvct runtime check skipped (otool gate still active)"
fi

cp "$DYLD_DIR/rt/rt_mach.c" "$M2/mut_rt_ow.c"
python3 -I - "$M2/mut_rt_ow.c" <<'PY'
import pathlib, sys
p = pathlib.Path(sys.argv[1])
s = p.read_text()
old = "\tif (!(opt & M_OPT_SEND)) return mach_msg(rm, opt, 0, rl, rn, to, notify);\n"
assert s.count(old) == 1
p.write_text(s.replace(old, "\treturn KR_NOT_SUPPORTED;\n", 1))
PY
clang -arch arm64 -O2 -Wall -Wextra -Werror -I"$DYLD_DIR/rt" -c "$M2/mut_rt_ow.c" -o "$M2/mut_rt_ow.o" || { echo "FAIL: rt_mach ow mut compile"; exit 6; }
clang -arch arm64 -O2 -Wall -Wextra -Werror "$HERE/rt_mach_unit.c" "$M2/mut_rt_ow.o" -o "$M2/rt_mach_ow_mut" || { echo "FAIL: rt_mach ow mut link"; exit 6; }
codesign -s - -f "$M2/rt_mach_ow_mut"
ow_rc=0
bound "$M2/rt_mach_ow_mut" || ow_rc=$?
[ "$ow_rc" = 32 ] || { echo "FAIL: rt_mach_ow_notsup expected rc=32, got $ow_rc"; exit 6; }
echo "  ok: rt_mach mach_msg_overwrite separate-rm mutation caught (rc=32)"

mach_no_strays
echo "libsystem_m2 OK"
