#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# mach_msg (trap -47) to message-queue ports in the private libSystem (arm64 macOS only). The kill probes end in SIGKILL and leave
# crash reports in ~/Library/Logs/DiagnosticReports, so they run only with MACH_KILLS=1.
. "$(dirname "$0")/mach_common.sh"
mach_build
mach_guest m2 "$HERE/libsystem_machmsg.c"
L2=(insert_right_kr=0 send_kr=0 recv_kr=0 recv_id=1092 recv_payload=feedbeef recv_size=1c recv_timeout_kr=10004003
	sendrcv_kr=0 sendrcv_id=7 sendrcv_payload=1234 dead_dest_kr=10000010)
t2_ok() { mach_run m2 "$1"; [ "$rc" = 0 ] && want_all "$MD/m2.out" "${L2[@]}" > "$MD/m2.why"; }
echo "== T2a: mach_msg to queue ports"
t2_ok "$MD/libSystem.B.dylib" || { echo "FAIL: guest rc=$rc $(cat "$MD/m2.why" 2> /dev/null) $(head -c 200 "$MD/m2.err")"; exit 4; }
echo "  ok: ${#L2[@]} checks"
echo "== deletion probe: build without mach_msg"
src="$OUT/libsystem/msrc_nomsg"; rm -rf "$src"; cp -R "$LIBSYS_DIR" "$src"
sed -i '' 's/^kern_return_t mach_msg(/static kern_return_t mach_msg_unused(/' "$src/libsystem_mach.c"
mkdir -p "$OUT/libsystem/mm_nomsg"
if "$src/build.sh" "$src" "$OUT/libsystem/mm_nomsg" > "$OUT/libsystem/mm_nomsg.build" 2>&1; then echo "FAIL: dylib linked without mach_msg"; exit 6; fi
echo "  ok: link fails without mach_msg"
echo "== mutation probes (each must be caught)"
mach_mutate send_bit mach_msg.h 's/MACH_OPT_SEND = 0x1/MACH_OPT_SEND = 0x2/'
! t2_ok "$MUT" || { echo "FAIL: send bit mutation not caught"; exit 6; }
echo "  ok: SEND bit 1 -> 2 fails the loopback (rc=$rc)"
if [ "${MACH_KILLS:-0}" = 1 ]; then
	mach_mutate noclass mach_msg.h 's/#define MACH_CLASS_QUEUE 0x400000000UL/#define MACH_CLASS_QUEUE 0UL/'
	mach_run m2 "$MUT"
	[ "$rc" = 137 ] || { echo "FAIL: missing destination class: rc=$rc, want 137 (SIGKILL)"; exit 6; }
	echo "  ok: without the queue class the guest is SIGKILLed (rc 137, not a hang)"
else echo "  skipped: kill probe (MACH_KILLS=1)"; fi
mach_no_strays
[ "$fail" = 0 ] && echo "libsystem_machmsg OK"
