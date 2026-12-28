#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# -O2 guest under dyld + launch for the libSystem calls objc4 and CoreFoundation need beyond libc: backtrace and its symbols,
# abort_with_reason, the asl and feature stubs, section and segment lookups, task_threads and thread_get_state, port-set members and mk_timer. The public lines must equal a host probe's against the live libSystem (on HOST_ARCH;
# the arm64 host also smoke-runs an x86_64 build under Rosetta 2). Every run is bounded; mutation probes must fail.
. "$(dirname "$0")/mach_common.sh"
GUEST_ARCH=(-arch arm64) # arch-lint: guest
DYLD_DIR="$MLDR/dyld-port"
PREBUILT_DYLD_DIR="${PREBUILT_DYLD_DIR:-${DYLD_OUT:-$REPO/build-macos/dyld/out}}"
TM="$OUT/libsystem/objcsup_rt"
R="$TM/root"
cleanup() {
	if [ -n "${OUT:-}" ]; then
		rm -rf "$OUT/libsystem"/msrc_osu_* "$OUT/libsystem"/mm_osu_*
	fi
}
trap cleanup EXIT
mach_build

mkdir -p "$TM" "$R/usr/lib" "$R/app" "$TM/scratch"
if [ ! -x "$PREBUILT_DYLD_DIR/dyld" ]; then
	OUT="$PREBUILT_DYLD_DIR" env -u EXT "$DYLD_DIR/build.sh" > "$TM/dyld.build" 2>&1 || { tail -20 "$TM/dyld.build"; exit 2; }
fi
CF=(-arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
clang "${CF[@]}" -c "$MLDR/macho_map.c" -o "$TM/macho_map.o"
clang "${CF[@]}" -c "$MLDR/gmem.c" -o "$TM/gmem.o"
clang "${CF[@]}" -c "$DYLD_DIR/launch.c" -o "$TM/launch.o"
clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$TM/macho_map.o" "$TM/gmem.o" "$TM/launch.o" -o "$TM/launch"
codesign -s - -f "$TM/launch" 2> /dev/null
cp "$PREBUILT_DYLD_DIR/dyld" "$TM/dyld"
codesign -s - -f "$TM/dyld" 2> /dev/null

# macho_args FILE: the segments and sections the linker recorded (otool -l), as S:seg:vmaddr:vmsize and T:seg:sect:addr:size
macho_args() {
	otool -l "$1" | python3 -I -c '
import sys
seg = sec = None
for l in sys.stdin:
    f = l.split()
    if len(f) < 2: continue
    if f[0] == "cmd": seg = sec = None
    elif f[0] == "segname" and seg is None and sec is None: seg = {"n": f[1]}
    elif f[0] == "sectname": sec = {"s": f[1]}
    elif f[0] == "segname" and sec is not None: sec["g"] = f[1]
    elif f[0] == "addr" and sec is not None: sec["a"] = f[1]
    elif f[0] == "size" and sec is not None:
        print("T:%s:%s:%s:%s" % (sec["g"], sec["s"], sec["a"], f[1])); sec = None
    elif f[0] == "vmaddr" and seg is not None: seg["v"] = f[1]
    elif f[0] == "vmsize" and seg is not None:
        print("S:%s:%s:%s" % (seg["n"], seg["v"], f[1])); seg = None
'
}

echo "== host probe ($HOST_ARCH)"
clang -arch "$HOST_ARCH" -O1 -fno-inline -Wall -Werror -DHOST -I"$MLDR" "$HERE/libsystem_objcsup.c" -o "$TM/objcsup_host"
bound "$TM/objcsup_host" $(macho_args "$TM/objcsup_host") "D:$TM/scratch" > "$TM/host.out" || { echo "FAIL: host probe rc=$?"; cat "$TM/host.out"; exit 4; }
grep -qx 'pub.bt_chain=ok' "$TM/host.out" || { echo "FAIL: host probe chain"; cat "$TM/host.out"; exit 4; }
if arch -x86_64 /usr/bin/true 2> /dev/null; then # smoke: the same probe as x86_64 under Rosetta 2
	clang -arch x86_64 -O1 -fno-inline -Wall -Werror -DHOST -I"$MLDR" "$HERE/libsystem_objcsup.c" -o "$TM/objcsup_host_x86"
	bound arch -x86_64 "$TM/objcsup_host_x86" $(macho_args "$TM/objcsup_host_x86") > "$TM/host_x86.out" || { echo "FAIL: x86_64 host probe rc=$?"; exit 4; }
	grep -qx 'pub.bt_chain=ok' "$TM/host_x86.out" || { echo "FAIL: x86_64 host probe chain"; exit 4; }
	echo "  ok: x86_64 probe under Rosetta runs"
fi

clang "${GUEST_ARCH[@]}" -O1 -fno-inline -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main \
	-Wl,-no_fixup_chains -L"$MD/tbd" -lSystem -I"$LIBSYS_DIR/libc/include" -I"$MLDR" "$HERE/libsystem_objcsup.c" -o "$R/app/objcsup"
codesign -s - -f "$R/app/objcsup" 2> /dev/null
R="$(cd "$R" && pwd -P)"

GUEST_ARGS=($(macho_args "$R/app/objcsup") "D:$TM/scratch")
PRIV=(bt_symbol_names_libsystem bt_symbol_unknown_pc vm_remap_copies vm_remap_bad_args feature_false task_threads_exact)

# guest_run DYLIB [SECONDS] [ARGS...]: stdout in $TM/guest.out, stderr in $TM/guest.err, status in $rc
guest_run() {
	local dylib="$1" secs="${2:-30}"; shift; shift || true
	rc=0
	rm -f "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
	cp "$dylib" "$R/usr/lib/libSystem.B.dylib" || return 1
	perl -e 'alarm shift; exec @ARGV' -- "$secs" "$TM/launch" --root "$R" "$TM/dyld" "$R/app/objcsup" "$@" "${GUEST_ARGS[@]}" > "$TM/guest.out" 2> "$TM/guest.err" || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict"; exit 6; }
}
# guest_ok DYLIB [SECONDS]: clean exit, the public lines equal the host's, every priv line present and ok
guest_ok() {
	guest_run "$1" "${2:-30}"
	[ "$rc" = 0 ] || return 1
	diff <(grep '^pub\.' "$TM/host.out") <(grep '^pub\.' "$TM/guest.out") > "$TM/diff.out" || return 1
	grep -q '=bad$' "$TM/guest.out" && return 1
	for n in "${PRIV[@]}"; do grep -qx "priv.$n=ok" "$TM/guest.out" || { echo "missing priv.$n" > "$TM/diff.out"; return 1; }; done
	grep -q 'asl line for stderr' "$TM/guest.err" || { echo "asl line missing" > "$TM/diff.out"; return 1; }
	return 0
}

echo "== guest vs host (differential) and checks"
guest_ok "$MD/libSystem.B.dylib" || { echo "FAIL: guest rc=$rc"; cat "$TM/diff.out"; cat "$TM/guest.out"; head -c 300 "$TM/guest.err"; exit 4; }
echo "  ok: $(grep -c '^pub\.' "$TM/host.out") public lines identical, ${#PRIV[@]} private checks ok"

echo "== _Exit skips the atexit handlers (host and guest agree)"
rc=0; bound "$TM/objcsup_host" exit7 > "$TM/host7.out" || rc=$?; host7=$rc
guest_run "$MD/libSystem.B.dylib" 10 exit7
{ [ "$host7" = 7 ] && [ "$rc" = 7 ] && ! grep -q atexit "$TM/host7.out" "$TM/guest.out"; } || { echo "FAIL: _Exit host rc=$host7 guest rc=$rc"; cat "$TM/guest.out"; exit 4; }
echo "  ok: both exit 7 without running atexit"

echo "== abort_with_reason"
guest_run "$MD/libSystem.B.dylib" 10 abort_reason
{ [ "$rc" != 0 ] && ! grep -q survived "$TM/guest.out" && grep -q 'boom' "$TM/guest.err"; } || { echo "FAIL: abort_with_reason rc=$rc"; head -c 300 "$TM/guest.err"; exit 4; }
echo "  ok: aborted with its message (rc=$rc)"

echo "== no stack top: backtrace returns its first frame and reads nothing else"
# a LS_TEST_HOOKS build exports the switch that makes the calling thread's stack top unknown (the launcher-without-thread-service case)
mkdir -p "$TM/hooks"
LS_TEST_HOOKS=1 "$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$TM/hooks" > "$TM/hooks.build" 2>&1 || { echo "FAIL: hooks build"; tail -5 "$TM/hooks.build"; exit 2; }
clang "${GUEST_ARCH[@]}" -O1 -fno-inline -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main -DNOTOP \
	-Wl,-no_fixup_chains -L"$TM/hooks" -lSystem -I"$LIBSYS_DIR/libc/include" -I"$MLDR" "$HERE/libsystem_objcsup.c" -o "$R/app/objcsup_notop"
codesign -s - -f "$R/app/objcsup_notop" 2> /dev/null
# notop_ok DYLIB: the four planted chains and a plain call all stop at one frame, and nothing faults
notop_ok() {
	rc=0
	rm -f "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
	cp "$1" "$R/usr/lib/libSystem.B.dylib" || return 1
	perl -e 'alarm shift; exec @ARGV' -- 10 "$TM/launch" --root "$R" "$TM/dyld" "$R/app/objcsup_notop" notop > "$TM/notop.out" 2> "$TM/notop.err" || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict"; exit 6; }
	[ "$rc" = 0 ] && [ "$(grep -c '^notop\.bt_fake_.*=1$' "$TM/notop.out")" = 4 ] && grep -qx 'notop.bt_plain=1,0' "$TM/notop.out"
}
notop_ok "$TM/hooks/libSystem.B.dylib" || { echo "FAIL: notop rc=$rc"; cat "$TM/notop.out"; head -c 300 "$TM/notop.err"; exit 4; }
echo "  ok: n=1 for 1 MiB, 12 MiB, odd and descending chains and a plain call"

echo "== a 400-character reason is cut, not overrun, and keeps its newline"
guest_run "$MD/libSystem.B.dylib" 10 abort_long
len="$(wc -c < "$TM/guest.err" | tr -d ' ')"
{ [ "$rc" != 0 ] && [ "$(wc -l < "$TM/guest.err" | tr -d ' ')" = 1 ] && [ "$len" -ge 300 ] && [ "$len" -le 320 ] && [ -z "$(tail -c 1 "$TM/guest.err" | tr -d '\n')" ]; } \
	|| { echo "FAIL: abort_long rc=$rc stderr $len bytes"; head -c 400 "$TM/guest.err"; exit 4; }
echo "  ok: $len bytes, one line (rc=$rc)"

echo "== mutation probes (each must be caught)"
probe() { # NAME FILE SED [SECONDS]
	mach_mutate "osu_$1" "$2" "$3"
	! guest_ok "$MUT" "${4:-30}" || { echo "FAIL: mutation $1 not caught"; exit 6; }
	echo "  ok: $1 caught (rc=$rc)"
}
probe arc4random_buf_tail_unfilled libc/glue/glue.c 's/for (unsigned char \*p = buf; n;) {/for (unsigned char *p = buf; n > 1;) {/'
probe mk_timer_cancel_no_result libsystem_mach.c 's/MACH_T2(-94, timer, result_time)/MACH_T2(-94, timer, 0)/'
probe backtrace_symbols_offset_off_by_one libsystem_objcsup.c 's/(u64)pc - (u64)d.saddr);/(u64)pc - (u64)d.saddr + 1);/'
probe fls_off_by_one libc/glue/glue.c 's/(int)(sizeof v \* 8) - __builtin_clz/(int)(sizeof v * 8) - 1 - __builtin_clz/'
probe uniform_modulo_bias libc/glue/glue.c 's/unsigned int min = -upper % upper, r;/unsigned int min = 0, r;/'
probe buf_single_chunk libc/glue/glue.c 's/size_t k = n < 256 ? n : 256;/size_t k = n;/'
probe ftruncate_noop libsystem.s 's/^STUB ftruncate, 201/STUB ftruncate, 20/'
probe fsync_wrong libsystem.s 's/^STUB fsync, 95/STUB fsync, 20/'
probe sect_walk_off_by_one libsystem_objcsup.c 's/for (u32 i = 0; i < s->nsects; i++)/for (u32 i = 0; i + 1 < s->nsects; i++)/'
probe segment_size_filesize libsystem_objcsup.c 's/if (size) \*size = s->vmsize;/if (size) *size = s->filesize;/'
probe section_unslid libsystem_objcsup.c 's/return (unsigned char \*)(s->addr + (u64)slide_of(mh));/return (unsigned char *)s->addr;/'
probe timer_ignores_deadline libsystem_mach.c 's/MACH_T2(-93, timer, expire_time)/MACH_T2(-93, timer, 1)/'
probe threads_one libsystem_mach.c 's/\*count = m.body\[4\];/*count = 1;/'
probe state_words_shifted libsystem_mach.c 's/state\[i\] = m.body\[4 + i\];/state[i] = m.body[5 + i];/'
probe member_insert_noop libsystem_mach.c 's/MIG_PORT_INSERT_MEMBER, task, name, pset/MIG_PORT_EXTRACT_MEMBER, task, name, pset/'
probe bt_no_top libsystem_objcsup.c 's/ \&\& (u64)fp + 16 <= top//;s/ || (u64)next >= top//'
probe bt_no_align libsystem_objcsup.c 's/ \&\& !((u64)fp \& 15) \&\& (u64)fp + 16 <= top/ \&\& (u64)fp + 16 <= top/'
probe bt_no_ascend libsystem_objcsup.c 's/if (next <= fp || (u64)next >= top) break;/if ((u64)next >= top) break;/'
probe state_words_dropped libsystem_mach.c 's/for (mach_u32 i = 0; i < n; i++) state\[i\]/for (mach_u32 i = 0; i < n \&\& i < 100; i++) state[i]/'
probe bt_skips_frame libsystem_objcsup.c 's/u64 \*fp = __builtin_frame_address(0);/u64 *fp = (u64 *)((u64 *)__builtin_frame_address(0))[0];/'
probe bt_ignores_size libsystem_objcsup.c 's/while (n < size \&\& fp/while (fp/' 10
probe symbols_unknown_blank libsystem_objcsup.c 's/"%-4d%-35s 0x%016lx", i, "???"/"%-4d%-35s 0x%016lx", i, "?"/'
probe asl_silent libsystem_objcsup.c 's/write(2, msg, strlen(msg));//'
probe feature_true libsystem_objcsup.c 's/(void)default_value; return 0; }/(void)default_value; return 1; }/'
# a guessed window instead of one frame must fault or differ: mutated copy built with the hooks
src="$OUT/libsystem/msrc_osu_guess"; rm -rf "$src"; cp -R "$LIBSYS_DIR" "$src"
sed -i '' 's/if (!top) {/if (!top \&\& (top = (u64)fp + (1ul << 24)) == 0) {/' "$src/libsystem_objcsup.c"
cmp -s "$LIBSYS_DIR/libsystem_objcsup.c" "$src/libsystem_objcsup.c" && { echo "FAIL: probe bt_guess_window changed nothing"; exit 6; }
mkdir -p "$OUT/libsystem/mm_osu_guess"
LS_TEST_HOOKS=1 "$src/build.sh" "$src" "$OUT/libsystem/mm_osu_guess" > "$OUT/libsystem/mm_osu_guess.build" 2>&1 || { echo "FAIL: probe bt_guess_window did not build"; exit 6; }
! notop_ok "$OUT/libsystem/mm_osu_guess/libSystem.B.dylib" || { echo "FAIL: mutation bt_guess_window not caught"; exit 6; }
echo "  ok: bt_guess_window caught (rc=$rc)"
mach_mutate osu_reason_no_newline libsystem_objcsup.c 's/b\[n++\] = .\\n.;//'
guest_run "$MUT" 10 abort_long
[ -n "$(tail -c 1 "$TM/guest.err" | tr -d '\n')" ] || { echo "FAIL: mutation reason_no_newline not caught"; exit 6; }
echo "  ok: reason_no_newline caught"
mach_mutate osu_reason_silent libsystem_objcsup.c 's/write(2, b, (size_t)n);//'
guest_run "$MUT" 10 abort_reason
! grep -q boom "$TM/guest.err" || { echo "FAIL: mutation reason_silent not caught"; exit 6; }
echo "  ok: reason_silent caught (rc=$rc)"

mach_no_strays
[ "$fail" = 0 ] && echo "libsystem_objcsup OK"
