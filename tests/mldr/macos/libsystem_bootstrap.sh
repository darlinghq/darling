#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Guest bootstrap_look_up against machsrv (arm64 macOS only): the guest runs under the launcher as the child of the test-only
# echo_service (machsrv with one private service), which waits for it. Nothing outlives the run.
. "$(dirname "$0")/mach_common.sh"
MS="$REPO/src/startup/mldr/macos/machsrv"; EO="$OUT/machsrv"; mkdir -p "$EO"
mach_build
clang -arch "$HOST_ARCH" -O1 -Wall -Werror -I"$MS" "$MS/test/echo_service.c" "$MS/machsrv.c" "$MS/xpc_lookup.c" "$MS/xpc_dict.c" "$MS/proxy.c" -o "$EO/echo_service"
mach_guest m4 "$HERE/libsystem_bootstrap.c"
L4=(bootstrap_nonzero=1 lookup_kr=0 service_nonzero=1 echo_kr=0 echo_id=8 echo_payload=abcd lookup_unknown_kr=44e unknown_port_untouched=1 long_name_kr=4 silent_kr=10004003 reply_port_destroyed=1)
t4_ok() { # DYLIB: guest as the child of machsrv; the server log must show exactly the two lookups that were sent
	rc=0; bound "$EO/echo_service" "$MD/launcher" "$MD/m4" "$1" > "$MD/m4.out" 2> "$MD/m4.err" || rc=$?
	[ "$rc" = 0 ] && grep -qx "child_exit=0" "$MD/m4.err" && want_all "$MD/m4.out" "${L4[@]}" > "$MD/m4.why" &&
		[ "$(grep -c '^lookup status=' "$MD/m4.err")" = 2 ] && grep -qx "lookup status=0 name=darling.test.echo" "$MD/m4.err" &&
		grep -qx "lookup status=0 name=no.such.service" "$MD/m4.err"
}
echo "== T6a: guest bootstrap_look_up"
t4_ok "$MD/libSystem.B.dylib" || { echo "FAIL: rc=$rc $(cat "$MD/m4.why" 2> /dev/null) $(head -c 600 "$MD/m4.err")"; exit 4; }
echo "  ok: echo service found and answers; unknown name 1102 (0x44e); a 5000-byte name fails client-side (the server saw 2 lookups)"
echo "== deletion probe: symbol missing from the stub"
mkdir -p "$MD/tbd_del"; sed 's/, _bootstrap_look_up//' "$LIBSYS_DIR/libSystem.tbd" > "$MD/tbd_del/libSystem.tbd"
cmp -s "$MD/tbd_del/libSystem.tbd" "$LIBSYS_DIR/libSystem.tbd" && { echo "FAIL: deletion probe changed nothing"; exit 6; }
if clang -arch arm64 -O1 -ffreestanding -fno-builtin -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$MD/tbd_del" -lSystem -I"$HERE" "$HERE/libsystem_bootstrap.c" -o "$MD/m4_del" 2> /dev/null; then
	echo "FAIL: guest linked without the symbol"; exit 6; fi
echo "  ok: the guest does not link"
echo "== mutation probes (each must be caught)"
mach_mutate strtag libsystem_bootstrap.c 's/p = put_key(p, "name"); \*p++ = T_STR;/p = put_key(p, "name"); *p++ = T_U64;/'
! t4_ok "$MUT" || { echo "FAIL: wrong string tag not caught"; exit 6; }
echo "  ok: a name sent with the wrong tag is refused by the server and the lookup fails"
mach_mutate lookupid libsystem_bootstrap.c 's/LOOKUP_ID = 0x400000cf/LOOKUP_ID = 0x400000ce/'
! t4_ok "$MUT" || { echo "FAIL: wrong request id not caught"; exit 6; }
echo "  ok: a wrong request id gets no answer"
mach_mutate uncached_self libsystem_bootstrap.c 's/^extern mach_port_t libsystem_self_port(void);/extern mach_port_t mach_task_self_;/; s/mach_port_mod_refs(libsystem_self_port(), rp/mach_port_mod_refs(mach_task_self_, rp/'
! t4_ok "$MUT" || { echo "FAIL: leaked reply port not caught"; exit 6; }
grep -q reply_port_destroyed "$MD/m4.why" || { echo "FAIL: reply port probe failed the wrong check: $(cat "$MD/m4.why")"; exit 6; }
echo "  ok: a task name that was never cached leaves the reply port behind"
mach_no_strays
ps -axo command= | grep -F "$EO/" | grep -v grep && { echo "FAIL: machsrv left behind"; exit 3; }
[ "$fail" = 0 ] && echo "libsystem_bootstrap OK"
