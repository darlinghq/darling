#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The POSIX thread calls of the private libSystem against the host (same test sources, equal stdout), checks only ours can make, and
# mutation probes. Needs run.sh's $OUT/test/{launch,dyld}. Env: OUT, MUSL. Prints "pthread PASS".
set -euo pipefail
exec 3>&2 # the kill check reports here: mutation runs redirect stderr
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/pthread" # copies of signed files are removed first, everything else is overwritten
LS="$REPO/src/startup/mldr/macos/libsystem"
export LS_TEST_HOOKS=1 # the probes below use the test-only exports
export MUSL="${MUSL:-$REPO/build-macos/musl}"
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
limit() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }
mkdir -p "$D/ls" "$D/root/usr/lib" "$D/root/app" "$D/work" "$D/mut" "$D/ref"
R="$(cd "$D/root" && pwd -P)"
sign() { codesign -s - -f "$@" 2> /dev/null; }
RES="$(clang -print-resource-dir)/include"
TESTS="pthread_main pthread_cond_main thr_exit"
"$LS/build.sh" "$LS" "$D/ls"
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
for t in $TESTS; do
	[ -e "$HERE/$t.c" ] || continue
	clang -arch arm64 -O2 -Wall -DGUEST -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$D/ls" -lSystem "$HERE/$t.c" -o "$R/app/$t"
	clang -arch arm64 -O2 -Wall "$HERE/$t.c" -o "$D/ref/$t"
	sign "$R/app/$t" "$D/ref/$t"
done
echo "ok: built the private root and, from the same sources, the host references"

rc=0
run_ours() { local root="$1" t="$2"; shift 2; rc=0; (cd "$D/work" && limit env -i "$T/launch" --root "$root" "$T/dyld" "$root/app/$t" "$@" < /dev/null > "$D/ours.out" 2> "$D/ours.err") || rc=$?; [ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6; }; }
run_ref() { local t="$1"; shift; rc=0; (cd "$D/work" && limit env -i "$D/ref/$t" "$@" < /dev/null > "$D/ref.out" 2> "$D/ref.err") || rc=$?; }
check() { # root test: nonzero when ours differs from the host (stdout and status)
	local root="$1" t="$2" ro
	run_ours "$root" "$t"; ro=$rc; run_ref "$t"
	[ "$ro" = "$rc" ] && [ "$ro" = 0 ] || { echo "$t: rc ours=$ro host=$rc $(head -c 200 "$D/ours.err")"; return 1; }
	cmp -s "$D/ours.out" "$D/ref.out" || { echo "$t differs from the host:"; diff "$D/ref.out" "$D/ours.out" | head -8; return 1; }
}
own_want() { printf 'foreign initialiser: lock 22 trylock 22 (EINVAL 22)\ncond_wait on a platform initialiser: 22 (EINVAL 22)\ncond_wait on a mutex it does not own: 1 (EPERM 1)\nstack rounded to 98304\npthread_exit value 5, live threads before 1 after 1\n'; }
check_own() { # root: the lines only ours can print
	run_ours "$1" pthread_main own
	[ "$rc" = 0 ] && [ "$(tail -5 "$D/ours.out")" = "$(own_want)" ] || { echo "own checks: rc=$rc $(tail -5 "$D/ours.out" | tr '\n' '|') $(head -c 200 "$D/ours.err")"; return 1; }
}
check_exit() { # root: exit from a worker, main returning past a detached worker, and two threads calling exit at once
	local root="$1" m ro want
	for m in "exit:5" "detached:6"; do
		run_ours "$root" thr_exit "${m%:*}"; ro=$rc; run_ref thr_exit "${m%:*}"
		[ "$ro" = "${m#*:}" ] && [ "$rc" = "$ro" ] && cmp -s "$D/ours.out" "$D/ref.out" || { echo "thr_exit ${m%:*}: rc ours=$ro host=$rc want ${m#*:}, ours: $(tr '\n' '|' < "$D/ours.out")"; return 1; }
	done
	for _ in 1 2 3; do
		run_ours "$root" thr_exit race
		[ "$rc" = 7 ] && [ "$(sort -u "$D/ours.out")" = atexit ] && [ "$(grep -c . "$D/ours.out")" = 17 ] || { echo "thr_exit race: rc=$rc, ours: $(tr '\n' '|' < "$D/ours.out")"; return 1; }
	done
}
check_cond_own() { # the last four lines: waits on a mutex held twice (depth restored, then a non-owner's cond_wait) and cond_timedwait
	run_ours "$1" pthread_cond_main own
	local want="cond wait on a mutex held twice: 1
after the wait: unlock 0, trylock from another thread 16 (EBUSY 16), unlock 0
cond_wait by a non-owner: recursive 1, normal 1 (EPERM 1); the owner's unlocks 0 0 0
timedwait: past 60 min 60 to 60 rec 60/0/0 (ETIMEDOUT 60), bad 22 22 22 for 22 (EINVAL 22), nonown 1 (EPERM 1), sig 0/1"
	[ "$rc" = 0 ] && [ "$(tail -4 "$D/ours.out")" = "$want" ] || { echo "cond own: rc=$rc $(tail -4 "$D/ours.out" | tr '\n' '|') $(head -c 150 "$D/ours.err")"; return 1; }
}
check_all() { check "$1" pthread_main && check_own "$1" && check_exit "$1" && { [ ! -e "$R/app/pthread_cond_main" ] || { check_cond_own "$1" && check "$1" pthread_cond_main; }; }; }
echo "== ours against the host"
check_all "$R" || { echo "FAIL: the differential run"; exit 1; }
echo "ok: create/join value, detach, self, mutex kinds (EDEADLK, EPERM, recursion, exclusion): identical stdout to the host"
echo "ok: a stack size of 0x14001 reads back as 98304 (a 16K multiple); pthread_exit from inside the function removes its table entry"
[ ! -e "$R/app/pthread_cond_main" ] || echo "ok: condition variables, once and thread-specific keys with destructors: identical stdout to the host"

echo "ok: exit from a worker runs that thread's TLV destructor, then the atexit handler once, with its status; main returning past a detached worker ends the process with main's status; a second exit called while the first one's handlers run waits, so all 17 handlers run once and the status is the first caller's: same as the host"
echo "== mutation probes"
mutate() { # name file sed-expression
	local name="$1" file="$2" expr="$3" M="$D/mut/$1"
	mkdir -p "$M/src" "$M/out" "$M/root/usr/lib" "$M/root/app"
	cp "$LS"/*.s "$LS"/*.c "$LS"/*.h "$LS"/*.tbd "$LS"/test_hooks.txt "$LS"/strip_dep.py "$LS"/tbd_symbols.py "$LS"/build.sh "$M/src/"
	cp -R "$LS/libc/." "$M/src/libc/"
	cp "$M/src/$file" "$M/src/$file.orig"
	sed -i '' -e "$expr" "$M/src/$file"
	cmp -s "$M/src/$file" "$M/src/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	"$M/src/build.sh" "$M/src" "$M/out"
	rm -f "$M/root/usr/lib/libSystem.B.dylib"; cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"
	rm -rf "$M/root/app"; cp -R "$R/app/." "$M/root/app/"
	if check_all "$(cd "$M/root" && pwd -P)" > "$D/mut/$name.log" 2>&1; then echo "FAIL: mutation '$name' survived the suite"; exit 1; fi
	echo "ok: mutation '$name' is caught ($(head -1 "$D/mut/$name.log" | cut -c1-110))"
}
mutate exit_skips_cleanup libsystem_thread.c '/^__attribute__((noreturn)) void libsystem_thread_exit/,/^}/{/thread_cleanup();/d;}'
mutate stack_not_rounded libsystem_pthread.c 's/a->stack = (n + STACK_UNIT - 1) & ~(size_t)(STACK_UNIT - 1);/a->stack = n;/'
mutate join_returns_zero libsystem_pthread.c 's/^int pthread_join(pthread_t t, void \*\*ret) { return libsystem_thread_join(t, ret); }/int pthread_join(pthread_t t, void **ret) { libsystem_thread_join(t, ret); if (ret) *ret = 0; return 0; }/'
mutate recursive_as_normal libsystem_pthread.c 's/if (m->type == T_RECURSIVE) { m->depth++; return 0; }//'
mutate self_always_equal libsystem_pthread.c 's/^pthread_t pthread_self(void) { return libsystem_thread_host_self(); }/pthread_t pthread_self(void) { return (pthread_t)1; }/'
mutate errorcheck_relock_allowed libsystem_pthread.c 's/if (m->type == T_ERRORCHECK) return EDEADLK;//'
mutate trylock_no_owner libsystem_pthread.c 's/if (__atomic_load_n(&m->owner, __ATOMIC_RELAXED) == me \&\& m->type == T_RECURSIVE) { m->depth++; return 0; }//'
mutate detach_attr_ignored libsystem_pthread.c 's/if (!r \&\& a \&\& a->detach == 2) libsystem_thread_detach(\*t);//'
mutate destroy_always_ok libsystem_pthread.c 's/return m->word ? EBUSY : 0;/return 0;/'
mutate foreign_init_accepted libsystem_pthread.c 's/if (__atomic_load_n(&m->word, __ATOMIC_RELAXED) > 2) return EINVAL;//'
mutate key_delete_keeps_values libsystem_thread.c 's/for (int i = 0; i < SLOTS; i++) table\[i\].vals\[key\] = 0;//'
mutate cond_wait_keeps_depth libsystem_pthread.c 's/^\tm->depth = 1; \/\/ a recursive.*//'
mutate dtor_rounds_one libsystem_thread.c 's/DTOR_ROUNDS = 4/DTOR_ROUNDS = 1/'
mutate cond_wait_foreign_accepted libsystem_pthread.c '/^int pthread_cond_wait/,/^}/{/> 2) return EINVAL;/d;}'
mutate cond_wait_owner_unchecked libsystem_pthread.c '/^int pthread_cond_wait/,/^}/{/!= libsystem_thread_key()) return EPERM;/d;}'
mutate depth_not_restored libsystem_pthread.c 's/^\tm->depth = depth;$//'
mutate unlock_any_thread libsystem_pthread.c 's/if (m->type != T_NORMAL \&\& __atomic_load_n(&m->owner, __ATOMIC_RELAXED) != libsystem_thread_key()) return EPERM;//'
mutate signal_lost libsystem_pthread.c 's/libsystem_wake_word(&c->seq, [01]);//'
mutate once_runs_twice libsystem_pthread.c 's/if (__atomic_compare_exchange_n(&o->state, &z, 1, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) {/if (z == 0) {/'
mutate key_dtor_skipped libsystem_thread.c 's/key_dtor\[i\]((void \*)v);//'
mutate key_values_shared libsystem_thread.c 's/^\tt->vals\[key\] = v;/\ttable[0].vals[key] = v;/'
mutate exit_not_serialised libsystem_dyld.c 's/^\tlibsystem_rlock(&exit_lock);//'
mutate exit_ends_one_thread libsystem_dyld.c 's/^\t_exit(status);/\tpthread_exit((void *)0);/;s/^void exit(int status)$/extern void pthread_exit(void *);\nvoid exit(int status)/'
mutate timedwait_ignores_timeout libsystem_pthread.c 's/return wr == -ETIMEDOUT ? ETIMEDOUT : r;/return r;/'
mutate timedwait_bad_nsec_ok libsystem_pthread.c 's/abstime->tv_nsec >= 1000000000L/0/'
echo "pthread PASS"
