#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Standalone -O2 guest test for batch 2 of libdispatch-needed private libSystem symbols, plus parity and mutation probes.
. "$(dirname "$0")/mach_common.sh"
cleanup() { if [ -n "${OUT:-}" ]; then rm -rf "$OUT/libsystem"/msrc_dsym2_* "$OUT/libsystem"/mm_dsym2_*; fi; }
trap cleanup EXIT
mach_build

echo "== link-time facts & parity"
[ -z "$(nm -u "$MD/libSystem.B.dylib")" ] || { echo "FAIL: undefined symbols in libSystem.B.dylib"; exit 5; }
rb_lines="$(otool -l "$MD/libSystem.B.dylib" | grep -E 'rebase_size|bind_size')"
[ "$(printf '%s\n' "$rb_lines" | wc -l | tr -d ' ')" -eq 4 ] || { echo "FAIL: expected 4 rebase/bind size lines"; exit 5; }
printf '%s\n' "$rb_lines" | grep -qv ' 0$' && { echo "FAIL: non-zero rebase/bind size"; exit 5; }
tbd_cnt="$(python3 -I "$LIBSYS_DIR/tbd_symbols.py" "$LIBSYS_DIR/libSystem.tbd" | wc -l | tr -d ' ')"
exp_cnt="$(nm -gU "$MD/libSystem.B.dylib" | wc -l | tr -d ' ')"
tbd_syms="$(python3 -I "$LIBSYS_DIR/tbd_symbols.py" "$LIBSYS_DIR/libSystem.tbd" | LC_ALL=C sort | tr '\n' ' ')"
exp_syms="$(nm -gU "$MD/libSystem.B.dylib" | awk '{print $3}' | LC_ALL=C sort | tr '\n' ' ')"
[ "$tbd_cnt" = 308 ] && [ "$exp_cnt" = 308 ] && [ "$tbd_syms" = "$exp_syms" ] && [ "$tbd_syms" = "$LIBSYS_EXPORTS " ] || {
	echo "FAIL: tbd($tbd_cnt)/dylib($exp_cnt)/LIBSYS_EXPORTS mismatch"
	exit 5
}
echo "  ok: rebase_size=0 bind_size=0 nm_u=0 exports/tbd/LIBSYS_EXPORTS parity 308/308/308 OK"

clang -arch arm64 -O2 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main \
	-Wl,-no_fixup_chains -Wl,-bind_at_load -L"$MD/tbd" -lSystem -I"$HERE" "$HERE/libsystem_dispatch_syms2.c" -o "$MD/dsyms2"
codesign -s - -f "$MD/dsyms2" 2> /dev/null

EXPECT=(
	sigfillset_ok=1 sigdelset_ok=1 getprogname_ok=1
	dprintf_ok=1 syslog_ok=1 mach_error_string_ok=1
	malloc_engaged_nano_zero=1 posix_memalign_ok=1
	sysctl_ok=1 mach_get_times_ok=1
)
dsyms2_ok() {
	: > "$MD/dsyms2.why"
	mach_run dsyms2 "$1"
	[ "$rc" = 0 ] && want_all "$MD/dsyms2.out" "${EXPECT[@]}" > "$MD/dsyms2.why"
}

echo "== -O2 guest run"
dsyms2_ok "$MD/libSystem.B.dylib" || { echo "FAIL: guest rc=$rc $(cat "$MD/dsyms2.why" 2>/dev/null) $(head -c 200 "$MD/dsyms2.err")"; cat "$MD/dsyms2.out" 2>/dev/null; exit 4; }
echo "  ok: ${#EXPECT[@]} checks passed"

echo "== mutation probes (each must be caught)"
mach_mutate dsym2_sigfill libsystem_bsd.c 's/\*set = ~0u;/*set = 0u;/'
! dsyms2_ok "$MUT" && grep -q 'sigfillset_ok' "$MD/dsyms2.why" || { echo "FAIL: sigfillset mutation not caught"; exit 6; }
echo "  ok: sigfillset ~0u->0u caught"

mach_mutate dsym2_sigdel libsystem_bsd.c 's/signum > LS_NSIG/signum >= LS_NSIG/'
! dsyms2_ok "$MUT" && grep -q 'sigdelset_ok' "$MD/dsyms2.why" || { echo "FAIL: sigdelset NSIG bound mutation not caught"; exit 6; }
echo "  ok: sigdelset >NSIG->=NSIG caught"

mach_mutate dsym2_dprintf libsystem_bsd.c 's/if ((size_t)n < sizeof stack)/if (1)/'
! dsyms2_ok "$MUT" && grep -q 'dprintf_ok' "$MD/dsyms2.why" || { echo "FAIL: dprintf long-line mutation not caught"; exit 6; }
echo "  ok: dprintf stack-only truncation caught"

mach_mutate dsym2_nano libsystem_malloc.c 's/int malloc_engaged_nano(void) { return 0; }/int malloc_engaged_nano(void) { return 1; }/'
! dsyms2_ok "$MUT" && grep -q 'malloc_engaged_nano_zero' "$MD/dsyms2.why" || { echo "FAIL: malloc_engaged_nano mutation not caught"; exit 6; }
echo "  ok: malloc_engaged_nano 0->1 caught"

mach_mutate dsym2_pmemalign libsystem_malloc.c 's/if (!memptr || alignment < sizeof(void \*) || (alignment & (alignment - 1)) != 0) return 22;/if (!memptr) return 22;/'
! dsyms2_ok "$MUT" && grep -q 'posix_memalign_ok' "$MD/dsyms2.why" || { echo "FAIL: posix_memalign alignment check mutation not caught"; exit 6; }
echo "  ok: posix_memalign alignment check bypass caught"

mach_mutate dsym2_staligned libsystem_malloc.c '/if (b->state == ST_ALIGNED)/ s/ST_ALIGNED/0/'
! dsyms2_ok "$MUT" || { echo "FAIL: ST_ALIGNED free mutation not caught"; exit 6; }
echo "  ok: free ST_ALIGNED->0 caught"

mach_mutate dsym2_sysctl libsystem_mach.c 's#oidlen / sizeof oid\[0\]#(oidlen / sizeof oid[0]) - 1#'
! dsyms2_ok "$MUT" && grep -q 'sysctl_ok' "$MD/dsyms2.why" || { echo "FAIL: sysctlbyname oidlen mutation not caught"; exit 6; }
echo "  ok: sysctlbyname oidlen-1 caught"

mach_mutate dsym2_mgt libsystem_mach.c 's/if (abs_time) \*abs_time = mach_absolute_time();/if (0) *abs_time = 0;/'
! dsyms2_ok "$MUT" && grep -q 'mach_get_times_ok' "$MD/dsyms2.why" || { echo "FAIL: mach_get_times abs_time mutation not caught"; exit 6; }
echo "  ok: mach_get_times abs_time skip caught"

mach_mutate dsym2_macherr libsystem_mach.c 's/case 0x10000005:/case 0x10000006:/'
! dsyms2_ok "$MUT" && grep -q 'mach_error_string_ok' "$MD/dsyms2.why" || { echo "FAIL: mach_error_string SEND code mutation not caught"; exit 6; }
echo "  ok: mach_error_string 0x10000005->0x10000006 caught"

mach_no_strays
[ "$fail" = 0 ] && echo "libsystem_dispatch_syms2 OK"
