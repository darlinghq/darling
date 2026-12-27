#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Self ports and port lifecycle in the private libSystem (arm64 macOS only): functional check on the guest libsystem_mach.c,
# the deletion probe (drop the Mach wrappers) and one mutation probe per property.
. "$(dirname "$0")/mach_common.sh"
mach_build
mach_guest m1 "$HERE/libsystem_mach.c"
L1=(task_self_stable=1 names_distinct=1 allocate_kr=0 insert_right_kr=0 dealloc_kr=0 dealloc_again_kr=11 mod_refs_drop_kr=0
	mod_refs_again_fails=1 construct_kr=0 destruct_kr=0 vm_allocate_kr=0 vm_allocate_aligned=1 vm_dealloc_kr=0)
t1_ok() { # DYLIB: 0 if the guest exits 0 and prints every expected line
	mach_run m1 "$1"
	[ "$rc" = 0 ] && want_all "$MD/m1.out" "${L1[@]}" > "$MD/m1.why"
}
echo "== T1: self ports, port lifecycle, vm_allocate on the private libSystem"
t1_ok "$MD/libSystem.B.dylib" || { echo "FAIL: guest rc=$rc $(cat "$MD/m1.why" 2> /dev/null) $(head -c 200 "$MD/m1.err")"; exit 4; }
echo "  ok: ${#L1[@]} checks"
# the guest's calls are bound to our image: its bindings name libSystem.B.dylib, the only dependency
[ "$(otool -L "$MD/m1" | tail -n +2 | wc -l | tr -d ' ')" = 1 ] || { echo "FAIL: guest has other dependencies"; exit 5; }
echo "== deletion probe: build without the Mach wrappers"
src="$OUT/libsystem/msrc_del"; rm -rf "$src"; cp -R "$LIBSYS_DIR" "$src"
sed -i '' -e 's/ libsystem_mach; do/; do/' -e 's# "$OUT/libsystem_mach.o"##' "$src/build.sh"
mkdir -p "$OUT/libsystem/mm_del"
if "$src/build.sh" "$src" "$OUT/libsystem/mm_del" > "$OUT/libsystem/mm_del.build" 2>&1; then
	echo "FAIL: dylib linked without the Mach wrappers"; exit 6
fi
echo "  ok: link fails without libsystem_mach.c"
echo "== mutation probes (each must be caught)"
mach_mutate task_self_fresh libsystem_mach.c 's/^mach_port_t mach_task_self(void) { return (mach_port_t)MACH_T1(MACH_N_TASK_SELF, 0); }/mach_port_t mach_task_self(void) { return (mach_port_t)MACH_T1(MACH_N_REPLY_PORT, 0); }/'
! t1_ok "$MUT" || { echo "FAIL: task_self mutation not caught"; exit 6; }
grep -q "task_self_stable" "$MD/m1.why" || { echo "FAIL: task_self mutation failed the wrong check: $(cat "$MD/m1.why")"; exit 6; }
echo "  ok: mach_task_self returning a fresh port fails task_self_stable"
mach_mutate host_is_task libsystem_mach.c 's/MACH_T1(MACH_N_HOST_SELF, 0)/MACH_T1(MACH_N_TASK_SELF, 0)/'
! t1_ok "$MUT" || { echo "FAIL: host_self mutation not caught"; exit 6; }
grep -q "names_distinct" "$MD/m1.why" || { echo "FAIL: host_self mutation failed the wrong check: $(cat "$MD/m1.why")"; exit 6; }
echo "  ok: mach_host_self using the task trap fails names_distinct"
mach_no_strays
[ "$fail" = 0 ] && echo "libsystem_mach OK"
