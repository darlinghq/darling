#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# -O2 guest under dyld + launch for os_unfair_lock, the recursive lock and the thread-specific key table of the private libSystem.
# The public os_unfair_lock lines must equal a host probe's against the live libSystem. Every run is bounded; mutation probes must each fail.
. "$(dirname "$0")/mach_common.sh"
GUEST_ARCH=(-arch arm64) # arch-lint: guest
DYLD_DIR="$MLDR/dyld-port"
PREBUILT_DYLD_DIR="${PREBUILT_DYLD_DIR:-${DYLD_OUT:-$REPO/build-macos/dyld/out}}"
TM="$OUT/libsystem/oslock_rt"
R="$TM/root"
cleanup() {
	if [ -n "${OUT:-}" ]; then
		rm -rf "$OUT/libsystem"/msrc_osl_* "$OUT/libsystem"/mm_osl_*
	fi
}
trap cleanup EXIT
mach_build

mkdir -p "$TM" "$R/usr/lib" "$R/app"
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

# the host probe runs on HOST_ARCH; the guest is always arm64
echo "== host probe ($HOST_ARCH)"
clang -arch "$HOST_ARCH" -O2 -Wall -Werror -DHOST "$HERE/libsystem_oslock.c" -o "$TM/oslock_host"
bound "$TM/oslock_host" > "$TM/host.out" || { echo "FAIL: host probe rc=$?"; exit 4; }
if arch -x86_64 /usr/bin/true 2> /dev/null; then # smoke: the same probe as x86_64 under Rosetta 2
	clang -arch x86_64 -O2 -Wall -Werror -DHOST "$HERE/libsystem_oslock.c" -o "$TM/oslock_host_x86"
	bound arch -x86_64 "$TM/oslock_host_x86" > "$TM/host_x86.out" || { echo "FAIL: x86_64 host probe rc=$?"; exit 4; }
	cmp -s "$TM/host.out" "$TM/host_x86.out" || { echo "FAIL: x86_64 host probe differs"; exit 4; }
	echo "  ok: x86_64 probe under Rosetta identical"
fi
grep -qx 'pub.contend=80000' "$TM/host.out" || { echo "FAIL: host probe counter"; cat "$TM/host.out"; exit 4; }

clang "${GUEST_ARCH[@]}" -O2 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main \
	-Wl,-no_fixup_chains -L"$MD/tbd" -lSystem -I"$LIBSYS_DIR/libc/include" "$HERE/libsystem_oslock.c" -o "$R/app/oslock"
codesign -s - -f "$R/app/oslock" 2> /dev/null
R="$(cd "$R" && pwd -P)"

PRIV=(three_sleepers_all_acquire recursive_depth2 recursive_other_thread_excluded recursive_still_held recursive_tryunlock_not_owner recursive_free_other_takes
	recursive_contend inline_forms key_create_loop key0_never_used key_create_100_live reserved_set_get_without_init key_init_rejects_low key_init_rejects_high key_init_ok
	reserved_main_roundtrip reserved_thread_value reserved_dtor_at_exit delete_keeps_reserved has_direct_tsd_zero dynamic_keys_enough not_threaded_yet
	main_np_main main_np_thread is_threaded_after_create getname_self getname_bad_handle)

# guest_run DYLIB [SECONDS] [ARGS...]: stdout in $TM/guest.out, stderr in $TM/guest.err, status in $rc
guest_run() {
	local dylib="$1" secs="${2:-30}"; shift; shift || true
	rc=0
	rm -f "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
	cp "$dylib" "$R/usr/lib/libSystem.B.dylib" || return 1
	perl -e 'alarm shift; exec @ARGV' -- "$secs" "$TM/launch" --root "$R" "$TM/dyld" "$R/app/oslock" "$@" > "$TM/guest.out" 2> "$TM/guest.err" || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict"; exit 6; }
}
# guest_ok DYLIB [SECONDS]: clean exit, the public lines equal the host's, every priv line present and ok
guest_ok() {
	guest_run "$1" "${2:-30}"
	[ "$rc" = 0 ] || return 1
	diff <(grep '^pub\.' "$TM/host.out") <(grep '^pub\.' "$TM/guest.out") > "$TM/diff.out" || return 1
	grep -q 'out of keys' "$TM/guest.err" || { echo "key exhaustion printed no message" > "$TM/diff.out"; return 1; }
	grep -q '=bad$' "$TM/guest.out" && return 1
	for n in "${PRIV[@]}"; do grep -qx "priv.$n=ok" "$TM/guest.out" || { echo "missing priv.$n" > "$TM/diff.out"; return 1; }; done
	return 0
}

echo "== guest vs host (differential) and checks"
guest_ok "$MD/libSystem.B.dylib" || { echo "FAIL: guest rc=$rc"; cat "$TM/diff.out"; cat "$TM/guest.out"; head -c 300 "$TM/guest.err"; exit 4; }
echo "  ok: $(grep -c '^pub\.' "$TM/host.out") public lines identical, ${#PRIV[@]} private checks ok"
echo "  $(grep '^priv.dynamic_key_high_water' "$TM/guest.out") (headroom: 128 keys, 0 and 40-59 reserved)"

# abort_ok DYLIB MODE: the guest dies by abort() with a message and never reaches its "survived" line
abort_ok() {
	guest_run "$1" 10 "$2"
	[ "$rc" != 0 ] && ! grep -q survived "$TM/guest.out" && grep -q 'os_unfair_' "$TM/guest.err"
}
echo "== owner asserts abort"
for m in abort_owner abort_unlock abort_runlock; do
	abort_ok "$MD/libSystem.B.dylib" "$m" || { echo "FAIL: $m rc=$rc did not abort with a message"; cat "$TM/guest.out" "$TM/guest.err" | head -5; exit 4; }
	echo "  ok: $m aborted (rc=$rc)"
done

echo "== mutation probes (each must be caught)"
probe() { # NAME FILE SED [SECONDS]
	mach_mutate "osl_$1" "$2" "$3"
	! guest_ok "$MUT" "${4:-30}" || { echo "FAIL: mutation $1 not caught"; exit 6; }
	echo "  ok: $1 caught (rc=$rc)"
}
probe wake_noop libsystem_lock.c 's/^void libsystem_wake_word(volatile u32 \*w, int all) {.*/void libsystem_wake_word(volatile u32 *w, int all) { (void)w; (void)all; }/' 10
[ "$rc" = 142 ] || [ "$rc" = 14 ] || echo "  note: wake_noop rc=$rc (expected the alarm)"
probe dtor_not_run_without_init libsystem_thread.c 's/key_dtor\[key\] = dtor;//'
probe key_exhaustion_silent libsystem_thread.c '/out of keys/d'
probe reserved_needs_init libsystem_thread.c 's/(key_used\[key\] || (key >= RESERVED_LO \&\& key <= RESERVED_HI))/key_used[key]/'
probe delete_wipes_reserved libsystem_thread.c 's/if (key_used\[key\]) {/if (key_valid(key)) {/'
probe key_create_zero libsystem_thread.c 's/for (int i = 1; i < KEYS; i++) {/for (int i = 0; i < KEYS; i++) {/'
probe key_create_reserved libsystem_thread.c 's/if (i >= RESERVED_LO \&\& i <= RESERVED_HI) continue;//'
probe_abort() { # NAME MODE FILE SED
	mach_mutate "osl_$1" "$3" "$4"
	! abort_ok "$MUT" "$2" || { echo "FAIL: mutation $1 not caught"; exit 6; }
	echo "  ok: $1 caught (rc=$rc)"
}
probe_abort assert_owner_noop abort_owner libsystem_oslock.c 's/void os_unfair_lock_assert_owner(const unfair_t \*l) {.*/void os_unfair_lock_assert_owner(const unfair_t *l) { (void)l; }/'
probe_abort runlock_unchecked abort_runlock libsystem_oslock.c 's/if (!owned((unfair_t \*)&l->word)) lock_die("os_unfair_recursive_lock: unlock by/if (0) lock_die("os_unfair_recursive_lock: unlock by/'
probe_abort unlock_unchecked abort_unlock libsystem_oslock.c 's/if (!owned(l)) lock_die("os_unfair_lock: unlock by/if (0) lock_die("os_unfair_lock: unlock by/'
probe sleeper_tag_dropped libsystem_oslock.c 's/tag = WAITERS;//' 10
probe unlock_clears_late libsystem_oslock.c 's/if (__atomic_exchange_n(w, 0, __ATOMIC_RELEASE) \& WAITERS) libsystem_wake_word(w, 0);/__atomic_store_n(w, 0, __ATOMIC_RELEASE);/' 10

# a reserved maximum past the key table must not build
src="$OUT/libsystem/msrc_osl_assert"; rm -rf "$src"; cp -R "$LIBSYS_DIR" "$src"
sed -i '' -e 's/RESERVED_HI = 59/RESERVED_HI = 130/' "$src/libsystem_thread.c"
cmp -s "$LIBSYS_DIR/libsystem_thread.c" "$src/libsystem_thread.c" && { echo "FAIL: probe static_assert changed nothing"; exit 6; }
mkdir -p "$OUT/libsystem/mm_osl_assert"
if "$src/build.sh" "$src" "$OUT/libsystem/mm_osl_assert" > "$OUT/libsystem/mm_osl_assert.build" 2>&1; then echo "FAIL: reserved max >= KEYS built"; exit 6; fi
grep -q 'reserved keys must fit' "$OUT/libsystem/mm_osl_assert.build" || { echo "FAIL: build failed for another reason"; tail -3 "$OUT/libsystem/mm_osl_assert.build"; exit 6; }
echo "  ok: reserved max >= KEYS breaks the build"

mach_no_strays
[ "$fail" = 0 ] && echo "libsystem_oslock OK"
