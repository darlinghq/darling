#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Four guest threads doing bootstrap_look_up and mach_msg at the same time on the private libSystem, under machsrv and the guest dyld:
# once through the raw trap -47 path and once through the launcher's host mach_msg fallback (GUEST_DARLING_MACH_MSG_MODE=fallback; a
# launcher without host ops must refuse that mode, which shows the child saw it). Prints "libsystem_thr_mach OK".
. "$(dirname "$0")/mach_common.sh"
MS="$REPO/src/startup/mldr/macos/machsrv"
DYLD_DIR="$REPO/src/startup/mldr/macos/dyld-port"
DYLD_OUT="${PREBUILT_DYLD_DIR:-${DYLD_OUT:-$REPO/build-macos/dyld/out}}"
. "$(dirname "$0")/need_dyld.sh"
need_dyld "$DYLD_OUT"
TM="$OUT/thr_mach"; MO="$TM/srv"; R="$TM/root"
mkdir -p "$MO" "$R/usr/lib" "$R/app"
mach_build
clang -arch "$HOST_ARCH" -O2 -Wall -Werror -I"$MS" "$MS/machsrv_main.c" "$MS/machsrv.c" "$MS/xpc_lookup.c" "$MS/xpc_dict.c" "$MS/proxy.c" -o "$MO/machsrv"
CF=(-arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
clang "${CF[@]}" -c "$MLDR/macho_map.c" -o "$TM/macho_map.o"
clang "${CF[@]}" -c "$MLDR/gmem.c" -o "$TM/gmem.o"
clang "${CF[@]}" -c "$DYLD_DIR/launch.c" -o "$TM/launch.o"
clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$TM/macho_map.o" "$TM/gmem.o" "$TM/launch.o" -o "$TM/launch"
codesign -s - -f "$TM/launch" 2>/dev/null
# a launcher that offers no host mach_msg ops (and no thread service is not needed to show the mode)
sed -e 's/"darling_mach_ops=0x"/"darling_no_ops=0x"/' -e 's|#include "../|#include "|g' "$DYLD_DIR/launch.c" > "$TM/launch_no_ops.c"
! cmp -s "$DYLD_DIR/launch.c" "$TM/launch_no_ops.c" || { echo "FAIL: launch_no_ops edit changed nothing"; exit 6; }
clang "${CF[@]}" -c "$TM/launch_no_ops.c" -o "$TM/launch_no_ops.o"
clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$TM/macho_map.o" "$TM/gmem.o" "$TM/launch_no_ops.o" -o "$TM/launch_no_ops"
codesign -s - -f "$TM/launch_no_ops" 2>/dev/null
copy_dyld "$TM/dyld"; codesign -s - -f "$TM/dyld" 2>/dev/null
guest_build() { # DYLIB-STUB-DIR: the guest linked against that libSystem stub
	clang -arch arm64 -O2 -Wall -Werror -fno-stack-protector -ffreestanding -fno-builtin -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains \
		-L"$MD/tbd" -lSystem -I"$HERE" "$DYLD_DIR/thr_mach.c" -o "$R/app/thr_mach" && codesign -s - -f "$R/app/thr_mach" 2>/dev/null
}
guest_build
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$MD/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
R="$(cd "$R" && pwd -P)"

KVS=(reg_kr=0 bad_lookups_and_sends=0 thread_names_distinct=1 recv_kr=0 payload=54480000 payload=54480001 payload=54480002 payload=54480003)
run_thr() { # LAUNCHER ROOT ENV...
	local lbin="$1" root="$2"; shift 2
	rc=0
	env "$@" perl -e 'alarm 60; exec @ARGV' -- "$MO/machsrv" --allowlist "$MS/allowlist.txt" --run "$lbin" --root "$root" "$TM/dyld" "$root/app/thr_mach" >"$TM/t.out" 2>"$TM/t.err" || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&2; exit 6; }
}
thr_pass() { # LAUNCHER ROOT ENV...: rc 0 and every wanted key=value (each of the four payloads once)
	run_thr "$@"
	[ "$rc" = 0 ] && want_all "$TM/t.out" "${KVS[@]}" > "$TM/t.why" && [ "$(grep -c '^reg_kr=0x0000000000000000$' "$TM/t.out")" = 4 ] && [ "$(grep -c '^recv_kr=0x0000000000000000$' "$TM/t.out")" = 4 ]
}
echo "== four threads: bootstrap_look_up and mach_msg at once, raw trap -47"
thr_pass "$TM/launch" "$R" GUEST_DARLING_MACH_MSG_MODE=raw || { echo "FAIL: raw rc=$rc $(cat "$TM/t.why" 2>/dev/null) $(head -c 300 "$TM/t.out") $(tail -3 "$TM/t.err")"; exit 4; }
echo "  ok: 4 threads x 200 lookups of their own names return the registered ports, 4 messages arrive"
echo "== the same through the launcher's host mach_msg fallback"
run_thr "$TM/launch_no_ops" "$R" GUEST_DARLING_MACH_MSG_MODE=fallback
{ [ "$rc" = 70 ] && grep -q "requires valid darling_mach_ops" "$TM/t.err"; } || { echo "FAIL: a launcher without host ops must refuse fallback mode: rc=$rc $(tail -3 "$TM/t.err")"; exit 4; }
thr_pass "$TM/launch" "$R" GUEST_DARLING_MACH_MSG_MODE=fallback || { echo "FAIL: fallback rc=$rc $(cat "$TM/t.why" 2>/dev/null) $(head -c 300 "$TM/t.out") $(tail -3 "$TM/t.err")"; exit 4; }
echo "  ok: the child saw fallback mode (a launcher without ops exits 70), and with ops the same checks pass"
echo "== mutation: the request buffer static again (one for all threads)"
mach_mutate bs_static libsystem_bootstrap.c 's/^\tmach_u32 m\[(NAME_MAX + 512) \/ 4\];/\tstatic mach_u32 m[(NAME_MAX + 512) \/ 4];/'
MR="$TM/root_static"; mkdir -p "$MR/usr/lib" "$MR/app"; rm -f "$MR/usr/lib/libSystem.B.dylib"; cp "$MUT" "$MR/usr/lib/libSystem.B.dylib"; rm -f "$MR/app/thr_mach"; cp "$R/app/thr_mach" "$MR/app/thr_mach"; MR="$(cd "$MR" && pwd -P)"
if thr_pass "$TM/launch" "$MR" GUEST_DARLING_MACH_MSG_MODE=raw; then echo "FAIL: mutation 'bs_static' survived"; exit 6; fi
echo "  ok: mutation 'bs_static' is caught (rc=$rc $(grep '^bad_lookups' "$TM/t.out" | head -1))"
echo "== mutation: one shared copy buffer around the host mach_msg call (fallback path)"
mach_mutate fb_shared libsystem_mach.c 's#^\t\treturn g_host_ops->mach_msg_fn(msg, option, send_size, rcv_size, rcv_name, timeout, notify);#\t{ static char sb[8192]; unsigned long n = send_size > rcv_size ? send_size : rcv_size; if (n > sizeof sb) n = sizeof sb; __builtin_memcpy(sb, msg, n); kern_return_t k_ = g_host_ops->mach_msg_fn(sb, option, send_size, rcv_size, rcv_name, timeout, notify); __builtin_memcpy(msg, sb, n); return k_; }#'
MF="$TM/root_fb"; mkdir -p "$MF/usr/lib" "$MF/app"; rm -f "$MF/usr/lib/libSystem.B.dylib"; cp "$MUT" "$MF/usr/lib/libSystem.B.dylib"; rm -f "$MF/app/thr_mach"; cp "$R/app/thr_mach" "$MF/app/thr_mach"; MF="$(cd "$MF" && pwd -P)"
if thr_pass "$TM/launch" "$MF" GUEST_DARLING_MACH_MSG_MODE=fallback; then echo "FAIL: mutation 'fb_shared' survived"; exit 6; fi
echo "  ok: mutation 'fb_shared' is caught on the fallback path (rc=$rc $(grep '^bad_lookups' "$TM/t.out" | head -1))"
mach_no_strays
echo "libsystem_thr_mach OK"
