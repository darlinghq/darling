#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# dlopen, dlsym, dlclose, dlerror and dladdr from a guest through the ported dyld and our libSystem, diffed against the same source on the
# host, golden error texts, and mutation probes. Needs run.sh's $OUT/test/{launch,dyld}. Env: OUT, MUSL. Prints "dl PASS".
set -euo pipefail
exec 3>&2 # the kill check reports here: mutation runs redirect stderr
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
. "$HERE/../host/host_arch.sh"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/dl" # copies of signed files are removed first, everything else is overwritten
LS="$REPO/src/startup/mldr/macos/libsystem"
export LS_TEST_HOOKS=1 # dl_threads uses the dl test pause hook
export MUSL="${MUSL:-$REPO/build-macos/musl}"
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
CHECK=check_all # what mutate runs; set here so that an exported CHECK cannot make every mutation count as caught
limit() { perl -e 'alarm 60; exec @ARGV' -- "$@"; }
mkdir -p "$D/ls" "$D/root/usr/lib" "$D/root/app/lib" "$D/ref/lib" "$D/work"
R="$(cd "$D/root" && pwd -P)"; REF="$(cd "$D/ref" && pwd -P)"
sign() { codesign -s - -f "$@" 2> /dev/null; }

# --- build: the private libSystem, two dylibs and the guest for our root; the same sources for the host
"$LS/build.sh" "$LS" "$D/ls"
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
RES="$(clang -print-resource-dir)/include"
OLCF=(-arch arm64 -O2 -fno-stack-protector -ffreestanding -fno-builtin -nostdlib)
dylib() { # out install_name src [dependency dylib] [extra link flag]
	clang "${OLCF[@]}" -dynamiclib -Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache -install_name "$2" -L"$LS" -lSystem "$3" ${4:+"$4"} ${5:+"$5"} -o "$1"; sign "$1"
}
dylib "$R/app/lib/libX.dylib" /app/lib/libX.dylib "$HERE/dl_libx.c"
dylib "$R/app/lib/libY.dylib" /app/lib/libY.dylib "$HERE/dl_liby.c" "$R/app/lib/libX.dylib"
dylib "$R/app/lib/libZ.dylib" /app/lib/libZ.dylib "$HERE/dl_libz.c"
dylib "$R/app/lib/libW.dylib" /app/lib/libW.dylib "$HERE/dl_libw.c"
dylib "$R/app/lib/libCh.dylib" /app/lib/libCh.dylib "$HERE/dl_libctor.c"
for i in 1 2 3 4; do dylib "$R/app/lib/libZ$i.dylib" "/app/lib/libZ$i.dylib" "$HERE/dl_libz.c"; done # copies of Z for the threaded tests
for l in z:Z w:W; do clang -arch arm64 -O2 -dynamiclib -install_name "$REF/lib/lib${l#*:}.dylib" "$HERE/dl_lib${l%:*}.c" -o "$REF/lib/lib${l#*:}.dylib"; sign "$REF/lib/lib${l#*:}.dylib"; done
ln -sfn /usr/lib "$R/app/lib/escape" # inside the root, leads outside it
clang -arch arm64 -O2 -Wall -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$D/ls" -lSystem "$HERE/dl_threads.c" -o "$R/app/dl_threads"
sign "$R/app/dl_threads"
for g in dl_main dl_images; do
	clang -arch arm64 -O2 -Wall -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$LS" -lSystem "$HERE/$g.c" -o "$R/app/$g"
	clang -arch arm64 -O2 -Wall "$HERE/$g.c" -o "$REF/$g"
	sign "$R/app/$g" "$REF/$g"
done
clang -arch arm64 -O2 -dynamiclib -install_name "$REF/lib/libX.dylib" "$HERE/dl_libx.c" -o "$REF/lib/libX.dylib"
clang -arch arm64 -O2 -dynamiclib -install_name "$REF/lib/libY.dylib" "$HERE/dl_liby.c" "$REF/lib/libX.dylib" -o "$REF/lib/libY.dylib"
sign "$REF/lib/libX.dylib" "$REF/lib/libY.dylib"
[ "$(otool -L "$R/app/dl_main" | tail -n +2 | wc -l | tr -d ' ')" = 1 ] || { echo "FAIL: the guest has other dependencies"; exit 1; }
echo "ok: built the private root (libSystem, libX, libY, dl_main) and the host reference from the same sources"

rc=0
PROG=dl_main
run_ours() { # root args...
	local root="$1"; shift; rc=0
	(cd "$D/work" && limit env -i "$T/launch" --root "$root" "$T/dyld" "$root/app/$PROG" "$@" < /dev/null > "$D/ours.out" 2> "$D/ours.err") || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6; }
}
run_ref() { rc=0; (cd "$D/work" && limit env -i "$REF/$PROG" "$@" < /dev/null > "$D/ref.out" 2> "$D/ref.err") || rc=$?; }
die() { echo "FAIL: $*"; echo "--- rc=$rc"; cat "$D/ours.out" "$D/ours.err"; exit 1; }
has() { grep -qxF -- "$1" "$D/ours.out"; }

check_all() { # root: 1 on the first failed check of ours, 2 when the host reference fails (no verdict on ours)
	local root="$1"
	run_ours "$root" /app/lib; [ "$rc" = 0 ] || { echo "dl_main rc=$rc: $(cat "$D/ours.err")"; return 1; }
	run_ref "$REF/lib"; [ "$rc" = 0 ] || { echo "no verdict: host reference dl_main rc=$rc"; return 2; }
	cmp -s "$D/ours.out" "$D/ref.out" || { echo "differs from the host:"; diff "$D/ref.out" "$D/ours.out" | head -10; return 1; }
	[ "$(grep -c . "$D/ours.out")" -ge 25 ] || { echo "too little output"; return 1; }
	cp "$D/ours.out" "$D/dl_main.out"
	PROG=dl_images; run_ours "$root" /app/lib; local r1=$rc; run_ref "$REF/lib"; PROG=dl_main
	[ "$rc" = 0 ] || { echo "no verdict: host reference dl_images rc=$rc"; return 2; }
	[ "$r1" = 0 ] || { echo "dl_images rc=$r1: $(cat "$D/ours.err")"; return 1; }
	cmp -s "$D/ours.out" "$D/ref.out" || { echo "dl_images differs from the host:"; diff "$D/ref.out" "$D/ours.out" | head -10; return 1; }
	! grep -q "NO\|?" "$D/ours.out" && [ "$(grep -c . "$D/ours.out")" -ge 10 ] || { echo "dl_images reports a failure:"; cat "$D/ours.out"; return 1; }
	PROG=dl_threads
	run_ours "$root" load; [ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "loads: bad 0 0, images back to the start: yes" ] || { PROG=dl_main; echo "dl_threads load: rc=$rc $(head -c 200 "$D/ours.out") $(head -c 200 "$D/ours.err")"; return 1; }
	run_ours "$root" gate; [ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "dlsym waited for the other thread's initialiser: yes" ] || { PROG=dl_main; echo "dl_threads gate: rc=$rc $(head -c 200 "$D/ours.out") $(head -c 200 "$D/ours.err")"; return 1; }
	run_ours "$root" join; [ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "an initialiser waiting for another thread's dlsym finished: yes" ] || { PROG=dl_main; echo "dl_threads join: rc=$rc $(head -c 200 "$D/ours.out") $(head -c 200 "$D/ours.err")"; return 1; }
	run_ours "$root" lock; [ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "$(printf 'dlopen waited for the load: yes\ndlsym waited for the load: yes\ndlclose waited for the load: yes\ndladdr waited for the load: yes')" ] || { PROG=dl_main; echo "dl_threads lock: rc=$rc $(head -c 300 "$D/ours.out" | tr '\n' '|') $(head -c 200 "$D/ours.err")"; return 1; }
	run_ours "$root" closerace; [ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "dlclose collected images only after the other thread's initialiser finished: yes" ] || { PROG=dl_main; echo "dl_threads closerace: rc=$rc $(head -c 200 "$D/ours.out") $(head -c 200 "$D/ours.err")"; return 1; }
	run_ours "$root" timeout; [ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "$(printf 'dlclose -1 [dlclose: timed out waiting for a concurrent dlopen]\ndlsym NULL [dlsym: timed out waiting for a concurrent dlopen]\ndlopen NULL [dlopen: timed out waiting for a concurrent dlopen]\nafterwards dlclose 0')" ] || { PROG=dl_main; echo "dl_threads timeout: rc=$rc $(head -c 400 "$D/ours.out" | tr '\n' '|') $(head -c 200 "$D/ours.err")"; return 1; }
	run_ours "$root" errfree; [ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "heap bounded over 1000 threads that each fail a dlopen: yes" ] || { PROG=dl_main; echo "dl_threads errfree: rc=$rc $(head -c 200 "$D/ours.out") $(head -c 200 "$D/ours.err")"; return 1; }
	run_ours "$root" err; [ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "dlerror per thread: bad 0 0" ] || { PROG=dl_main; echo "dl_threads err: rc=$rc $(head -c 200 "$D/ours.out") $(head -c 200 "$D/ours.err")"; return 1; }
	for _ in 1 2 3 4 5 6 7 8 9 10; do
		run_ours "$root" cb; [ "$rc" = 0 ] && grep -q "other: 0$" "$D/ours.out" || { PROG=dl_main; echo "dl_threads cb: rc=$rc $(head -c 200 "$D/ours.out") $(head -c 200 "$D/ours.err")"; return 1; }
	done
	PROG=dl_main
	return 0
}
echo "== differential: ours against the host"
check_all "$R" || die "the differential run"
echo "ok: dlopen/dlsym/dlclose/dlerror/dladdr (open with a constructor, symbol and data lookup, RTLD_DEFAULT and RTLD_SELF, a dependency pulled in, refcounts and unload, missing file and symbol, bad handle): identical stdout to the host"
# the ordering of the constructor against the open is part of that output; check it explicitly as well
[ "$(sed -n '/^opening$/,/^opened X/p' "$D/dl_main.out" | tr '\n' ' ')" = "opening x ctor opened X: ok " ] || die "the constructor of X did not run inside dlopen"
echo "ok: X's constructor runs after 'opening' and before dlopen returns"

echo "ok: 2 threads x 2000 dlopen/dlsym/dlclose of different dylibs (no failure, image count back), a failed dlopen's message names its own thread's path while another thread succeeds, 4 threads registering image callbacks during dlopens see every image once"
echo "== golden error texts (ours only: the host's wording differs)"
run_ours "$R" /app/lib text; [ "$rc" = 0 ] || die "text run"
has "start: no error" && has "closes: no error" && has "bad handle: [invalid handle passed to dlclose()]" &&
	has "open missing: [dlopen(/app/lib/libNone.dylib, 2): image not found]" && has "probes: [dlsym(RTLD_DEFAULT, x_add): symbol not found]" &&
	grep -q '^missing symbol: \[dlsym(0x[0-9a-f]*, x_nothere): symbol not found\]$' "$D/ours.out" || die "dlerror texts: wrong"
echo "ok: dlerror is empty at start and after clean calls; exact texts for a missing symbol, an unknown RTLD_DEFAULT symbol, a missing file and a bad handle; a second dlerror is empty"
run_ours "$R" /app/lib confine; [ "$rc" = 0 ] && has "confined: refused" && has "confined through a symlink: refused" || die "confinement"
echo "ok: dlopen of a host path outside the root, and of one through a symlink in the root that leads outside it, is refused"
echo "== host unit test of the forwarders (a dyld without the entry, a null entry, caching)"
unit() { # source: build and run dl_unit against that copy of libsystem_dl.c
	clang -arch "$HOST_ARCH" -O2 -Wno-everything -c "$1" -o "$D/unit_dl.o" && clang -arch "$HOST_ARCH" -O2 -Wno-everything "$HERE/dl_unit.c" "$D/unit_dl.o" -o "$D/dl_unit" && limit "$D/dl_unit"
}
unit "$LS/libsystem_dl.c" > "$D/unit.log" 2>&1 || { cat "$D/unit.log"; die "forwarder unit test"; }
echo "ok: all 11 forwarders exit 72 with 'dyld has no <entry>' when the lookup fails or returns null, and look the entry up once; a wait lasts its limit in elapsed time, not counting a stop or time in which other loads complete, and releases dyld's lock"

echo "== mutation probes (each breaks one forwarder and the suite must notice)"
mutate() { # name file sed-expression [file2 sed-expression2]: a libSystem built from a mutated copy, run against the same guests and libraries
	local name="$1" file="$2" expr="$3" M="$D/mut/$1"
	mkdir -p "$M/src" "$M/out" "$M/root/usr/lib" "$M/root/app"
	cp "$LS"/*.s "$LS"/*.c "$LS"/*.h "$LS"/*.tbd "$LS"/test_hooks.txt "$LS"/strip_dep.py "$LS"/tbd_symbols.py "$LS"/build.sh "$M/src/"
	cp -R "$LS/libc/." "$M/src/libc/"
	cp "$M/src/$file" "$M/src/$file.orig"
	sed -i '' -e "$expr" "$M/src/$file"
	cmp -s "$M/src/$file" "$M/src/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	if [ -n "${5:-}" ]; then sed -i '' -e "$5" "$M/src/$4"; fi # an optional second edit: FILE2 EXPR2
	"$M/src/build.sh" "$M/src" "$M/out"
	rm -f "$M/root/usr/lib/libSystem.B.dylib"; cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"
	rm -rf "$M/root/app"; cp -R "$R/app/." "$M/root/app/"
	local v=0
	"$CHECK" "$(cd "$M/root" && pwd -P)" > "$D/mut/$name.log" 2>&1 || v=$?
	[ "$v" != 0 ] || { echo "FAIL: mutation '$name' survived the suite"; exit 1; }
	[ "$v" != 2 ] || { echo "FAIL: mutation '$name' is not counted, $(tail -1 "$D/mut/$name.log")"; exit 1; }
	echo "ok: mutation '$name' is caught ($(head -1 "$D/mut/$name.log"))"
}
# dlclose_unlocked is a race: repeat the load mode until it fails (97 of 100 single runs failed on a loaded Mac, so 10 passes in a row are next to impossible).
load_race() { # root
	for _ in 1 2 3 4 5 6 7 8 9 10; do
		PROG=dl_threads; run_ours "$1" load; PROG=dl_main
		[ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "loads: bad 0 0, images back to the start: yes" ] || { echo "dl_threads load: rc=$rc $(head -c 200 "$D/ours.out") $(head -c 200 "$D/ours.err")"; return 1; }
	done
}
mkdir -p "$D/mut"
check_all "$R" || die "the unmutated suite fails"
load_race "$R" || die "the unmutated load race fails"
mutate dlerror_always_null libsystem_dl.c 's/^\treturn ((char \*(\*)(void))dl_error_fn)();/\treturn 0;/'
mutate dlopen_mode_dropped libsystem_dl.c 's/(path, mode, __builtin_return_address(0))/(path, 0, __builtin_return_address(0))/'
mutate dlsym_no_caller libsystem_dl.c 's/(handle, name, __builtin_return_address(0))/(handle, name, 0)/'
mutate dlsym_handle_ignored libsystem_dl.c 's/(handle, name, __builtin_return_address(0))/((void *)-2, name, __builtin_return_address(0))/'
mutate dlclose_noop libsystem_dl.c 's/^\tint r = ((int (\*)(void \*))dl_close_fn)(handle);/\tint r = 0;/'
mutate dladdr_fails libsystem_dl.c 's/^\tint r = ((int (\*)(const void \*, Dl_info \*))dl_addr_fn)(addr, info);/\tint r = 0;/'
mutate dlopen_no_caller libsystem_dl.c 's/(path, mode, __builtin_return_address(0))/(path, mode, 0)/'
umutate() { # name sed-expression: a copy of libsystem_dl.c changed on purpose must fail the unit test
	mkdir -p "$D/mut"; cp "$LS/libsystem_dl.c" "$D/mut/$1.c"; sed -i '' -e "$2" "$D/mut/$1.c"
	cmp -s "$LS/libsystem_dl.c" "$D/mut/$1.c" && { echo "FAIL: mutation $1 changed nothing"; exit 1; }
	clang -arch "$HOST_ARCH" -O2 -Wno-everything -c "$D/mut/$1.c" -o "$D/unit_dl.o" 2> /dev/null || { echo "FAIL: mutation $1 does not build"; exit 1; }
	if unit "$D/mut/$1.c" > "$D/mut/$1.log" 2>&1; then echo "FAIL: mutation '$1' survived the unit test"; exit 1; fi
	echo "ok: mutation '$1' is caught by the unit test ($(head -1 "$D/mut/$1.log" | cut -c1-100))"
}
umutate entry_exit_code 's/_exit(72)/_exit(1)/'
umutate entry_null_unchecked 's/if (!_dyld_func_lookup(name, \&f) || !f) {/if (!_dyld_func_lookup(name, \&f)) {/'
umutate entry_not_cached 's/if (!dl_open_fn) dl_open_fn/dl_open_fn/'
umutate wait_counts_naps 's/d = now - w->last;/d = 100000ull * tb.denom \/ tb.numer;/'
umutate wait_stop_counts_whole 's/if (d > second) d = second;/(void)second;/'
umutate wait_timebase_swapped 's/tb\.denom \/ tb\.numer/tb.numer \/ tb.denom/g'
umutate dl_gate_never_gives_up 's/if (d >= w->left) return 1;/if (d >= w->left) return 0;/'
umutate wait_progress_ignored 's/ || done != w->done//'
umutate wait_nested_counts 's/if (libsystem_dl_depth_add(-1) == 0) /libsystem_dl_depth_add(-1); /'
umutate wait_giveup_is_progress 's/libsystem_dlerror_set(timed_out);/__atomic_add_fetch(\&dlopens_done, 1, __ATOMIC_SEQ_CST); libsystem_dlerror_set(timed_out);/'
umutate wait_limit_adds_up 's/w->last = now; w->left = libsystem/w->last = now; w->left += libsystem/'
umutate wait_default_10s 's/libsystem_dl_test_wait_ms = 30000;/libsystem_dl_test_wait_ms = 10000;/'
umutate wait_limit_wraps 's/libsystem_dl_test_wait_ms \* 1000000ull/libsystem_dl_test_wait_ms * 1000000u/'
umutate dlclose_timeout_keeps_lock '/^int dlclose/,/^}/{s/^\t\tlibsystem_dyld_unlock();$//;s/^\t\tnanosleep(&nap, 0);$/\t\tlibsystem_dyld_unlock(); nanosleep(\&nap, 0);/;}'
mutate dlopen_wrong_entry libsystem_dl.c 's/__dyld_dlopen_internal/__dyld_dlopen_internalx/'
mutate image_name_shifted libsystem_dl.c '/im_name_fn)(index)/s/(index)/(index + 1)/'
mutate image_slide_zero libsystem_dl.c '/^long _dyld_get_image_vmaddr_slide/,/^}/s/^\treturn ((long (\*)(u32))im_slide_fn)(index);/\treturn 0;/'
mutate image_header_wrong_index libsystem_dl.c '/im_header_fn)(index)/s/(index)/(0)/'
mutate add_image_dropped libsystem_dl.c '/^void _dyld_register_func_for_add_image/,/^}/s/^\t((void (\*)(void (\*)(const struct mach_header \*, long)))im_add_fn)(fn);/\t(void)fn;/'
mutate remove_image_dropped libsystem_dl.c '/^void _dyld_register_func_for_remove_image/,/^}/s/^\t((void (\*)(void (\*)(const struct mach_header \*, long)))im_remove_fn)(fn);/\t(void)fn;/'
mutate image_count_off libsystem_dl.c 's/^\treturn ((u32(\*)(void))im_count_fn)();/\treturn ((u32(*)(void))im_count_fn)() + 1;/'
mutate dlerror_buffer_global libsystem_dyld.c 's/struct dlerr \*b = pthread_getspecific(dlerr_key);/static struct dlerr *gb; struct dlerr *b = gb;/;s/pthread_setspecific(dlerr_key, n);/gb = n;/;s/return pthread_getspecific(dlerr_key) != 0;/return 1;/'
mutate dl_gate_removed libsystem_dl.c '/^static int dl_gate/,/^}/s/^\tint mine = libsystem_dl_depth_add(0);/\tint mine = 0; (void)timed_out; if (claim) __atomic_add_fetch(\&dlopens_in_flight, 1, __ATOMIC_SEQ_CST); return 0;/'
mutate dlsym_unlocked libsystem_dl.c '/^void \*dlsym/,/^}/{/libsystem_dyld_lock/d;/libsystem_dyld_unlock/d;/dl_gate(0, /d;}'
mutate dladdr_unlocked libsystem_dl.c '/^int dladdr/,/^}/{/libsystem_dyld_lock/d;/libsystem_dyld_unlock/d;}'
mutate dyld_lock_noop libsystem_dyld.c 's/libsystem_rlock(&dyld_lock);/(void)0;/;s/libsystem_runlock(&dyld_lock);/(void)0;/' libsystem_dl.c '/^static int dl_gate/,/^}/s/^\tint mine = libsystem_dl_depth_add(0);/\tint mine = 0; (void)timed_out; if (claim) __atomic_add_fetch(\&dlopens_in_flight, 1, __ATOMIC_SEQ_CST); return 0;/'
mutate dlclose_never_checks libsystem_dl.c 's/if (__atomic_load_n(&dlopens_in_flight, __ATOMIC_SEQ_CST) <= (unsigned)mine) break;/break;/'
mutate dlclose_check_before_lock libsystem_dl.c '/^int dlclose/,/^}/s/^\t\tif (libsystem_dl_test_pause) libsystem_dl_test_pause();/\t\tif (__atomic_load_n(\&dlopens_in_flight, __ATOMIC_SEQ_CST) > (unsigned)mine \&\& !waited_out(\&w)) { nanosleep(\&nap, 0); continue; }\n&/;/^int dlclose/,/^}/s/^\t\tif (__atomic_load_n(&dlopens_in_flight, __ATOMIC_SEQ_CST) <= (unsigned)mine) break;/\t\tbreak;/'
mutate dlclose_gives_up_silently libsystem_dl.c 's/libsystem_dlerror_set("dlclose: timed out waiting for a concurrent dlopen"); return -1;/break;/'
mutate dlsym_gives_up_silently libsystem_dl.c 's/if (dl_gate(0, "dlsym: timed out waiting for a concurrent dlopen")) return 0;/dl_gate(0, "");/'
mutate dlopen_gives_up_silently libsystem_dl.c 's/if (dl_gate(1, "dlopen: timed out waiting for a concurrent dlopen")) return 0;/if (dl_gate(1, "")) __atomic_add_fetch(\&dlopens_in_flight, 1, __ATOMIC_SEQ_CST);/'
mutate dlerr_key_no_destructor libsystem_dyld.c 's/pthread_key_create(&dlerr_key, free)/pthread_key_create(\&dlerr_key, 0)/'
CHECK=load_race mutate dlclose_unlocked libsystem_dl.c '/^int dlclose/,/^}/{/libsystem_dyld_lock/d;/libsystem_dyld_unlock/d;}'
mutate callbacks_unlocked libsystem_dl.c '/^void _dyld_register_func_for_add_image/,/^}/{/libsystem_dyld_lock/d;/libsystem_dyld_unlock/d;}'
echo "dl PASS"
