#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Real C programs built against OUR headers and libSystem run through the ported dyld, diffed (stdout, stderr, status) against
# the same sources on the host libSystem, plus own checks and mutation probes. Needs run.sh's $OUT/test/{launch,dyld}; env OUT, MUSL.
set -euo pipefail
unset $(git rev-parse --local-env-vars) # a hook or rebase -x exports GIT_DIR, and the pin probe below would commit there
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/libc" # overwritten in place; only the trees of a caught mutant are deleted
LS="$REPO/src/startup/mldr/macos/libsystem"
export MUSL="${MUSL:-$REPO/build-macos/musl}"
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
mkdir -p "$D/ls" "$D/root/usr/lib" "$D/root/app" "$D/ref" "$D/work"
R="$(cd "$D/root" && pwd -P)"

. "$HERE/lib_d0.sh"
DL="$(darling_dir "$MUSL" "$REPO")"

# --- build: our libSystem, and every test program twice (our headers + our libSystem, host defaults + host libSystem)
"$LS/build.sh" "$LS" "$D/ls"
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
for p in wcsort printf_conf malloc_stress libc_misc tty_probe strerr_probe tz_probe; do
	guest "$R/app/$p" "$HERE/libc/$p.c"
	ref_build "$D/ref/$p" "$HERE/libc/$p.c"
done
# the guests name only our libSystem, and the platform headers were not used
for p in wcsort printf_conf malloc_stress libc_misc tty_probe strerr_probe tz_probe; do
	[ "$(otool -L "$R/app/$p" | tail -n +2 | wc -l | tr -d ' ')" = 1 ] && otool -L "$R/app/$p" | grep -q '^	/usr/lib/libSystem.B.dylib ' || { echo "FAIL: $p has other dependencies"; exit 1; }
done
echo "ok: built 7 programs against our headers and our libSystem (one dependency each), and 7 host references from the same sources"

# --- inputs
W="$D/work"
printf '30\n5\n200\nbanana\n  17 apples\napple\n\n-4\n20\nzebra  crossing\n9\n' > "$W/mixed.txt"
printf 'no trailing newline\nlast 12' > "$W/nonl.txt"
: > "$W/empty.txt"
awk 'BEGIN { s = 1; for (i = 0; i < 6000; i++) { s = (s * 1103515245 + 12345) % 2147483648; printf "%d line %d\n", s % 100000, i } }' > "$W/big.txt"
printf '99999999999999999999\n-99999999999999999999\n7\n' > "$W/range.txt"
python3 -I -c "print('x' * 5000 + ' y')" > "$W/long.txt"
mkdir -p "$W/tzf"; cp "$HERE/libc/tzf/"* "$W/tzf/" # zone files made for the probe: refused ones (UTC), no footer, version 0, a rule only, a transition at INT64_MIN, all-ones leap entries
python3 -I -c "
import os
r = '/var/db/timezone/zoneinfo'
for d, _, fs in os.walk(r):
    for f in fs:
        p = os.path.join(d, f)
        if open(p, 'rb').read(4) == b'TZif': print(os.path.relpath(p, r))
" | LC_ALL=C sort > "$W/zones.txt" # every zone of the platform's database

TZ_INPLACE="loaded: 2026-07-01 02:00 +0200 CEST
truncated: 2026-07-01 02:00 +0200 CEST 1960-01-01 01:00 +0100 CET
truncated, read again: 2026-07-01 00:00 +0000 UTC
rewritten: 2026-07-01 00:00 +0000 UTC
rewritten, read again: 2026-07-01 09:00 +0900 JST"
run_pty() { # prefix argv...: prefix.out is the raw terminal output, prefix.rc the program's status (128 and up: a signal, or no run)
	local f="$1" o r=0 l; shift; l=limit; [ "$f" != "$D/ref" ] || l=ref_limit
	o="$(cd "$D/work" && $l python3 -I "$HERE/libc/pty_run.py" "$@")" || r=$?
	if [ "$r" = 0 ]; then r="${o##* }"; o="${o% *}"; [ "$r" -ge 0 ] || r=$((128 - r)); fi
	printf '%s\n' "$o" > "$f.out"; : > "$f.err"; echo "$r" > "$f.rc"
}
pty_ref() { run_pty "$D/ref" "$D/ref/tty_probe"; }
check_all() { # root: the positive suite against one libSystem root; nonzero on the first failed check
	local root="$1"
	same "$root" "wcsort mixed" wcsort mixed.txt || return 1; nonempty "wcsort mixed" || return 1
	XENV=(WCSORT_NUMERIC=1 WCSORT_NOTE=numeric); same "$root" "wcsort numeric" wcsort mixed.txt || return 1; XENV=()
	same "$root" "wcsort no trailing newline" wcsort nonl.txt || return 1
	same "$root" "wcsort empty" wcsort empty.txt || return 1
	same "$root" "wcsort big" wcsort big.txt || return 1
	same "$root" "wcsort range" wcsort range.txt || return 1
	same "$root" "wcsort long line" wcsort long.txt || return 1
	same "$root" "wcsort missing file" wcsort nothere.txt || return 1
	same "$root" "wcsort usage" wcsort || return 1
	same "$root" "printf conformance" printf_conf || return 1; nonempty "printf" || return 1
	same "$root" "malloc stress" malloc_stress || return 1
	same "$root" "libc misc" libc_misc "$W" first || return 1
	same "$root" "strerror table (own wording, kept conventional texts)" strerr_probe "$HERE/libc/strerror_kept.tsv" || return 1
	while IFS="$(printf '\t')" read -r n txt; do # every kept row is in the documented table, with its text
		grep -qF "| $n | E" "$HERE/../PROVENANCE.md" && grep -qF "| $txt |" "$HERE/../PROVENANCE.md" || { echo "strerror kept $n is not in PROVENANCE.md"; return 1; }
	done < "$HERE/libc/strerror_kept.tsv"
	grep -q "^entries 108 distinct, kept 27, unknown format ok, status 0$" "$D/ours.out" || { echo "strerror table checks: $(cat "$D/ours.out")"; return 1; }
	run_ours "$root" strerr_probe "$HERE/libc/strerror_kept.tsv" "$HERE/libc/strerror_own.tsv" # our golden wording: ours only, never the host
	grep -q "^own 81 status 0$" "$D/ours.out" || { echo "strerror own wording differs from strerror_own.tsv: $(cat "$D/ours.out")"; return 1; }
	for z in -unset UTC EST5EDT,M3.2.0,M11.1.0 :Europe/Berlin Europe/London America/New_York Australia/Sydney America/Sao_Paulo Asia/Kolkata Australia/Lord_Howe Asia/Singapore Europe/Moscow Asia/Tehran Asia/Tokyo Etc/GMT+5 "Not/A_Zone" "???" "XYZ-3" GB-Eire NZ-CHAT W-SU America/Anguilla MST America/Edmonton Africa/Abidjan Antarctica/Rothera \
		"<ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789>5<abcdefghijklmnopqrstuvwxyz0123456789>,M3.2.0,M11.1.0" AAAAAAAAAA5BBBBBBBBBB,M3.2.0,M11.1.0 \
		A5B,M99999999.1.1,M11.1.0 A5B,M3 A5B,M13.1.1,M11.1.0 EST5EDT,M3.2.0 iso3166.tab Asia/Kathmandu America/Nuuk \
		/usr/share/zoneinfo/Pacific/Kiritimati :/usr/share/zoneinfo/Pacific/Kiritimati ../zoneinfo/Pacific/Kiritimati; do
		same "$root" "tz probe TZ=$z" tz_probe "$z" || return 1; nonempty "tz probe $z" || return 1
	done
	for f in hugecount trunc60 badidx nofooter ver0 ruleonly int64min leap isdst2 type200 unsorted abbrchar; do
		same "$root" "tz probe crafted file $f" tz_probe "$W/tzf/$f" || return 1; nonempty "tz probe $f" || return 1
	done
	same "$root" "tz probe seconds of a hand-filled tm" tz_probe -seconds || return 1; nonempty "tz probe seconds" || return 1
	same "$root" "tz probe before any tzset" tz_probe -initial || return 1; nonempty "tz probe initial" || return 1
	for _ in 1 2 3; do # a race: one run without the locks passes now and then
		same "$root" "tz probe threads" tz_probe -threads || return 1
		grep -qx "threads done, mixed results: none" "$D/ours.out" || { echo "tz threads: $(cat "$D/ours.out" "$D/ours.err")"; return 1; }
	done
	same "$root" "tz probe every zone" tz_probe -sweep "$W/zones.txt" || return 1; nonempty "tz probe sweep" || return 1
	grep -q "^zones [0-9][0-9][0-9]$" "$D/ours.out" || { echo "tz sweep did not finish: $(tail -1 "$D/ours.out")"; return 1; }
	for _ in 1 2; do
		same "$root" "tz probe setenv races" tz_probe -setenv || return 1
		[ "$(grep -c "wrong results none$" "$D/ours.out")" = 3 ] || { echo "tz setenv races: $(cat "$D/ours.out" "$D/ours.err")"; return 1; }
	done
	for n in 510 511; do same "$root" "tz probe name of $n" tz_probe -longname $n || return 1; nonempty "tz long name" || return 1; done
	# ours only: after the leap entries the platform reads past its table here and shows their bytes as the DST name
	run_ours "$root" tz_probe -longname 511 "$W/tzf/leapff"
	[ "$(cat "$D/ours.rc")" = 0 ] && grep -q "^name of 511: tzname lengths 255 0, timezone 18000$" "$D/ours.out" || { echo "long name after a leap table: rc $(cat "$D/ours.rc") $(head -c 200 "$D/ours.out")"; return 1; }
	run_ours "$root" tz_probe -inplace "$W/inplace.zone" # ours only: the platform is told of a changed file by notifyd
	[ "$(cat "$D/ours.rc")" = 0 ] && [ "$(sed 's/ \[\([^]|]*\) | [^]]*\]/ \1/g' "$D/ours.out")" = "$TZ_INPLACE" ] || { echo "zone file changed in place: rc $(cat "$D/ours.rc") $(cat "$D/ours.out" "$D/ours.err")"; return 1; }
	same "$root" "libc misc, exit status 9" libc_misc "$W" first second || return 1
	grep -q "stdout without newline at exit" "$D/ours.out" || { echo "the final unflushed stdout text did not arrive: exit does not flush"; return 1; }
	# a pseudo terminal: isatty, the line buffering of stdout and the order against direct writes, byte for byte
	ref_get "pty tty_probe" pty_ref
	run_pty "$D/ours" "$T/launch" --root "$root" "$T/dyld" "$root/app/tty_probe"
	verdict "tty_probe on a pty" pty_ref || return 1
	grep -q "isatty 1 1 1" "$D/ours.out" || { echo "tty_probe on a pty does not see a terminal: $(cat "$D/ours.out")"; return 1; }
	return 0
}

echo "== D0: ours against the host (stdout, stderr, exit status)"
check_all "$R" || die "the positive suite"
echo "ok: wcsort (9 inputs incl. 6000 lines, a 5000 byte line, a missing file, usage), printf (about 40 formats incl. %e %f %g and snprintf truncation), malloc stress (60000 mixed operations), strings, strtol, qsort, ctype, setjmp, atexit, FILE I/O and program variables: identical stdout, stderr and status"
echo "ok: localtime_r, tzset, timezone, tzname and strftime %z %Z for 38 TZ settings and 12 made zone files (refused, no footer, version 0, rule only, a transition at INT64_MIN, a leap table, damaged tables), before any tzset, under threads that change TZ, and for every zone of the platform's database: identical to the host"
echo "ok: a loaded zone file truncated or rewritten in place does not fault: the loaded data stays, and it is read again after TZ has named another zone (ours only)"
echo "ok: text printed without a newline right before exit() arrives (exit flushes stdio after the atexit handlers)"

# --- checks only we can make: program variables from dyld, the stack guard, fail-loud heap paths, flush rules
guest "$R/app/libc_ours" "$HERE/libc/libc_ours.c" -fstack-protector-all
ours() { # root args...: libc_ours with the given mode, results in $D/ours.{out,err,rc}
	local root="$1"; shift; run_ours "$root" libc_ours "$@"
}
check_ours() { # root: nonzero on the first failure
	local root="$1" g1 g2
	ours "$root" vars; [ "$(cat "$D/ours.rc")" = 0 ] && grep -q "exec path boundary: exact fit 1, one byte short 1" "$D/ours.out" && grep -q "^envp is environ 1, _NSGetEnviron 1, argv 1, apple 1, progname 1 1, exec path 1, small buffer -1 needs [0-9]*, guard nonzero 1" "$D/ours.out" ||
		{ echo "program variables: $(cat "$D/ours.out" "$D/ours.err")"; return 1; }
	g1="$(cat "$D/ours.err")"; ours "$root" vars; g2="$(cat "$D/ours.err")"
	[ "$g1" != "$g2" ] || { echo "the stack guard is the same in two runs: $g1"; return 1; }
	ours "$root" fine; [ "$(cat "$D/ours.rc")" = 0 ] || { echo "a stack-protected function that does not overflow fails: rc $(cat "$D/ours.rc")"; return 1; }
	ours "$root" smash; [ "$(cat "$D/ours.rc")" = 134 ] && grep -q "stack smashing detected" "$D/ours.err" || { echo "stack smash not stopped: rc $(cat "$D/ours.rc")"; return 1; }
	ours "$root" double-free; [ "$(cat "$D/ours.rc")" = 134 ] && grep -q "already free" "$D/ours.err" || { echo "double free not caught: rc $(cat "$D/ours.rc")"; return 1; }
	ours "$root" wild-free; [ "$(cat "$D/ours.rc")" = 134 ] && grep -q "did not return" "$D/ours.err" || { echo "wild free not caught: rc $(cat "$D/ours.rc")"; return 1; }
	ours "$root" abort; [ "$(cat "$D/ours.rc")" = 134 ] && [ "$(cat "$D/ours.out")" = "" ] || { echo "abort: rc $(cat "$D/ours.rc") out [$(cat "$D/ours.out")]"; return 1; }
	ours "$root" exit-flush; [ "$(cat "$D/ours.rc")" = 0 ] && [ "$(cat "$D/ours.out")" = "flushed by exit" ] || { echo "exit does not flush"; return 1; }
	ours "$root" _exit-no-flush; [ "$(cat "$D/ours.rc")" = 0 ] && [ -z "$(cat "$D/ours.out")" ] || { echo "_exit flushed stdio"; return 1; }
	ours "$root" size; [ "$(cat "$D/ours.rc")" = 0 ] || { echo "malloc_size too small"; return 1; }
	ours "$root" big-unmapped; [ "$(cat "$D/ours.rc")" = 139 ] || [ "$(cat "$D/ours.rc")" = 138 ] || { echo "a freed big block is still mapped: rc $(cat "$D/ours.rc")"; return 1; }
	return 0
}
echo "== checks only we can make"
check_ours "$R" || die "ours-only checks"
echo "ok: main's envp, environ, _NSGetEnviron/_NSGetArgv, apple vector, __progname and _NSGetExecutablePath agree; the stack guard is random per run; with -fstack-protector-all an overflow dies with 'stack smashing detected' (134) and a clean frame runs"
echo "ok: a double free and a free of a foreign pointer abort with a message (134); abort() kills with 134; exit flushes stdio but _exit does not; malloc_size covers every request; a freed big block is unmapped"
no_fixups() { ! dyld_info -fixups "$1" | sed -n '/segment/,$p' | tail -n +2 | grep -q .; }
exports_match() { [ "$(nm -gU "$1" | awk '{print $3}' | LC_ALL=C sort | tr '\n' ' ')" = "$(python3 -I "$LS/tbd_symbols.py" "$LS/libSystem.tbd" | LC_ALL=C sort | tr '\n' ' ')" ]; }
no_fixups "$D/ls/libSystem.B.dylib" || die "the libSystem has rebase or bind fixups; the in-launcher mapper cannot load it"
echo "ok: libSystem.B.dylib carries no rebase or bind fixups (the in-launcher mapper has no such step)"
exports_match "$D/ls/libSystem.B.dylib" || die "the dylib's exports differ from libSystem.tbd"
echo "ok: the dylib exports exactly the symbols of libSystem.tbd ($(python3 -I "$LS/tbd_symbols.py" "$LS/libSystem.tbd" | wc -l | tr -d ' '))"

# the syscall wrappers must not keep a value in x1 across the svc (the kernel returns a second value there); a header that does must fail
"$HERE/libc/x1_probe.sh" "$LS/libc/shim" "$D/x1" > /dev/null || die "the syscall wrappers keep a value in x1 across svc"
mkdir -p "$D/x1m"; sed 's/"+r"(x0), "+r"(x1) : "r"(x16)/"+r"(x0) : "r"(x16), "r"(x1)/' "$LS/libc/shim/syscall_arch.h" > "$D/x1m/syscall_arch.h"
cmp -s "$D/x1m/syscall_arch.h" "$LS/libc/shim/syscall_arch.h" && die "the x1 mutation changed nothing"
if "$HERE/libc/x1_probe.sh" "$D/x1m" "$D/x1m/w" > /dev/null 2>&1; then die "an input-only x1 header passed the x1 probe"; fi
echo "ok: no syscall wrapper keeps a value in x1 across the svc (disassembly check), and a header with x1 as input only fails it"

# --- mutation probes: a libSystem built from a mutated copy of its sources (or of musl) must fail the suite
RUN="$(date +%Y%m%d-%H%M%S)-$$" # each run gets fresh probe trees: nothing is deleted, nothing stale is reused
mkdir -p "$D/mut/$RUN"
libc_check() { check_all "$1" && check_ours "$1"; }
MUT_CHECK=libc_check
check_all "$R" > /dev/null && check_ours "$R" > /dev/null || die "the unmutated suite fails"
mutate realloc_too_small ours libsystem_malloc.c 's/^\tvoid \*q = malloc(n);$/\tvoid *q = malloc(n \/ 2 + 1);/' 'FAIL: wcsort mixed differs'
# caught only by the malloc stress row's own errno checks, which the host-side FAILs used to mask
mutate calloc_overflow_no_errno ours libsystem_malloc.c 's/if (__builtin_mul_overflow(n, m, \&total)) { \*__error() = 12; return 0; }/if (__builtin_mul_overflow(n, m, \&total)) { return 0; }/' 'FAIL: malloc stress:'
# a FAIL printed by the probe itself, on the host and on ours alike, must still turn the row red
PF="$D/mut/$RUN/probe_fail"; mkdir -p "$PF/root/app" "$PF/ref"
sed 's/^\tfree(NULL);$/\tCHECK(0, "planted");/' "$HERE/libc/malloc_stress.c" > "$PF/malloc_stress.c"
cmp -s "$PF/malloc_stress.c" "$HERE/libc/malloc_stress.c" && die "the probe_fail mutation changed nothing"
guest "$PF/root/app/malloc_stress" "$PF/malloc_stress.c"
ref_build "$PF/ref/malloc_stress" "$PF/malloc_stress.c"
pfr="$(cd "$PF/root" && pwd -P)"; mkdir -p "$pfr/usr/lib"; cp "$R/usr/lib/libSystem.B.dylib" "$pfr/usr/lib/"
if REFDIR="$PF/ref" same "$pfr" "malloc stress (planted FAIL on both sides)" malloc_stress > "$PF.log" 2>&1; then die "a FAIL printed on both sides passed the row"; fi
grep -q "host run itself reports FAIL" "$PF.log" || die "the planted FAIL was not rejected as a host harness error: $(head -2 "$PF.log")"
echo "ok: a FAIL line printed by the probe on both sides is rejected ($(head -1 "$PF.log" | cut -c1-90))"
mutate qsort_direction musl src/stdlib/qsort.c 's/if(cmp(lf, rt, arg) >= 0) {/if(cmp(lf, rt, arg) <= 0) {/' 'FAIL: wcsort mixed differs'
mutate strtol_overflow musl src/internal/intscan.c 's/if (y>=lim) {/if (y>lim) {/' 'FAIL: libc misc differs'
mutate printf_left_pad musl src/stdio/vfprintf.c 's/if (fl \& (LEFT_ADJ | ZERO_PAD) || l >= w) return;/if (fl \& (ZERO_PAD) || l >= w) return;/' 'FAIL: wcsort mixed differs'
mutate printf_p_null ours libc/patches/0001-printf-darwin-output.patch 's/^+\t\t\tfl |= ALT_FORM | ALT_FORM_ALWAYS;/+\t\t\tfl |= ALT_FORM;/' 'FAIL: printf conformance differs'
mutate malloc_alignment ours libsystem_malloc.c 's/\*rounded = (need + 15) \& ~(size_t)15;/*rounded = (need + 7) \& ~(size_t)7;/' 'FAIL: malloc stress:'
mutate calloc_not_zeroed ours libsystem_malloc.c 's/if (((struct blk \*)p - 1)->state != ST_BIG) memset(p, 0, total);/(void)total;/' 'FAIL: malloc stress:'
mutate realloc_no_copy ours libsystem_malloc.c 's/^\tmemcpy(q, p, have < n ? have : n);$/\t(void)have;/' 'FAIL: wcsort mixed differs'
mutate double_free_undetected ours libsystem_malloc.c 's/if (b->state == ST_FREE) heap_die(.*$/(void)0;/' 'double free not caught'
mutate big_never_unmapped ours libsystem_malloc.c 's/^\t\tmunmap(b, b->size + sizeof \*b);$/\t\t(void)b;/' 'a freed big block is still mapped'
mutate exit_no_flush ours libsystem_dyld.c 's/^\t__stdio_exit();$/\t(void)0;/' 'FAIL: wcsort mixed differs'
mutate environ_not_set ours libc/glue/glue.c 's/NXArgc = argc; NXArgv = argv; environ = envp;/NXArgc = argc; NXArgv = argv;/' 'FAIL: wcsort numeric differs'
mutate isatty_never ours libc/glue/glue.c 's/return ioctl(fd, TIOCGETA, termios) == 0;/return 0;/' 'tty_probe on a pty differs'
mutate tiocgeta_wrong ours libc/shim/bits/ioctl.h 's/0x40487413/0x40487414/' 'tty_probe on a pty differs'
mutate fopen_no_trunc ours libc/shim/bits/fcntl.h 's/#define O_TRUNC 0x400/#define O_TRUNC 0x40000000/' 'FAIL: libc misc differs'
mutate longjmp_x29 ours libc/glue/setjmp.s 's/^\tldp x29, x30, \[x0, #80\]$/\tldr x30, [x0, #88]/' 'FAIL: libc misc differs'
mutate longjmp_x19 ours libc/glue/setjmp.s 's/^\tldp x19, x20, \[x0\]$/\tnop/' 'FAIL: libc misc differs'
mutate longjmp_x27 ours libc/glue/setjmp.s 's/^\tldp x27, x28, \[x0, #64\]$/\tnop/' 'FAIL: libc misc differs'
mutate longjmp_d8 ours libc/glue/setjmp.s 's/^\tldp d8, d9, \[x0, #104\]$/\tnop/' 'FAIL: libc misc differs'
mutate isatty_always ours libc/glue/glue.c 's/return ioctl(fd, TIOCGETA, termios) == 0;/return 1;/' 'FAIL: libc misc differs'
mutate guard_constant ours libc/glue/glue.c 's/if (getentropy_(&__stack_chk_guard, sizeof __stack_chk_guard)) die/__stack_chk_guard = 0x1234; if (0) die/' 'the stack guard is the same'
mutate setjmp_sp ours libc/glue/setjmp.s 's/^\tmov sp, x2$/\tnop/' 'FAIL: libc misc differs'
mutate strerror_dropped ours libc/glue/strerror.c 's/\[6\] = "[^"]*"/[6] = ""/' 'FAIL: libc misc differs'
mutate strerror_repeated ours libc/glue/strerror.c 's/\[15\] = "[^"]*"/[15] = "Device not present"/' 'FAIL: strerror table (own wording, kept conventional texts): our run'
mutate strerror_kept_changed ours libc/glue/strerror.c 's/"Permission denied"/"Access refused"/' 'FAIL: strerror table (own wording, kept conventional texts): our run'
mutate strerror_last_missing ours libc/glue/strerror.c 's/^\t\[107\] = .*$//' 'FAIL: strerror table (own wording, kept conventional texts): our run'
mutate strerror_swap_own_6_15 ours libc/glue/strerror.c 's/\[6\] = "Device not present"/[6] = "Not a block device"/;s/\[15\] = "Not a block device"/[15] = "Device not present"/' 'strerror own wording differs'
mutate strerror_swap_own_67_68 ours libc/glue/strerror.c 's/\[67\] = "Process limit reached"/[67] = "User limit reached"/;s/\[68\] = "User limit reached"/[68] = "Process limit reached"/' 'strerror own wording differs'
mutate strerror_own_49_changed ours libc/glue/strerror.c 's/\[49\] = "Address not available"/[49] = "Address unavailable"/' 'strerror own wording differs'
mutate strerror_own_0_changed ours libc/glue/strerror.c 's/\[0\] = "No error"/[0] = "Success"/' 'strerror own wording differs'
mutate strerror_r_nul_off_by_one ours libc/glue/strerror.c 's/if (len >= n) {/if (len > n) {/' 'FAIL: strerror table (own wording, kept conventional texts) differs'
mutate strerror_r_erange_dropped ours libc/glue/strerror.c 's/if (n == 0) return r ? r : ERANGE;/if (n == 0) return 0;/' 'FAIL: strerror table (own wording, kept conventional texts) differs'
mutate strerror_unknown_format ours libc/glue/strerror.c 's/"Unknown error: %d"/"Unknown error %d"/' 'FAIL: libc misc differs'
# meant to hang: longjmp(jb, 0) then returns 0, so libc_misc jumps again for ever
MAY_HANG=1 mutate longjmp_zero ours libc/glue/setjmp.s 's/^\tcsinc w0, w1, wzr, ne.*$/\tmov w0, w1/' 'FAIL: libc misc differs'
# time zones: what is ours around Darling's localtime.c (the locks, start-up state, the glue, the build flags and strftime)
MAY_HANG=1 mutate tz_lock_never_released ours libc/tzshim/libc_private.h 's/^#define _pthread_rwlock_unlock(l) .*/#define _pthread_rwlock_unlock(l) ((void)(l))/' 'FAIL: tz probe TZ=-unset differs'
mutate tz_no_locks ours libc/tzshim/libc_private.h 's/^\(#define _pthread_rwlock_[a-z]*(l)\) .*/\1 ((void)(l))/' 'FAIL: tz probe threads differs'
mutate tz_tzname_not_set_at_start ours libc/glue/glue.c 's/^\t__tz_init();$/\t(void)0;/' 'FAIL: tz probe before any tzset differs'
mutate tz_timezone_not_stored ours libc/glue/tz.c 's/{ timezone = v; }/{ (void)v; }/' 'FAIL: tz probe TZ='
mutate tz_env_not_read ours libc/glue/tz.c 's/char \*copy = v ? strdup(v) : 0;/char *copy = 0;/' 'FAIL: tz probe TZ='
mutate tz_always_setugid ours libc/glue/tz.c 's/return __syscall(SYS_issetugid) != 0;/return 1;/' 'FAIL: tz probe TZ='
mutate tz_wrong_zone_directory ours libc/build_libc.sh 's|/usr/share/zoneinfo"|/usr/share/nozoneinfo"|' 'FAIL: tz probe TZ=:Europe/Berlin differs'
mutate tz_strftime_z_utc ours libc/patches/0006-strftime-z-darwin.patch 's/long off = tm->tm_isdst ? -__darwin_altzone : -timezone,/long off = 0,/' 'FAIL: tz probe TZ='
mutate tz_strftime_z_gmtoff ours libc/patches/0006-strftime-z-darwin.patch 's/long off = tm->tm_isdst ? -__darwin_altzone : -timezone,/long off = tm->__tm_gmtoff,/' 'FAIL: tz probe TZ='
mutate tz_strftime_z_standard_only ours libc/patches/0006-strftime-z-darwin.patch 's/long off = tm->tm_isdst ? -__darwin_altzone : -timezone,/long off = -timezone,/' 'FAIL: tz probe TZ='
mutate tz_strftime_Z_dst_name ours libc/patches/0006-strftime-z-darwin.patch 's/tzname\[tm->tm_isdst > 0\]/tzname[0]/' 'FAIL: tz probe TZ='
mutate tz_strftime_no_tzset ours libc/patches/0006-strftime-z-darwin.patch 's|^+\ttzset(); /\*.*$|+\t(void)0;|' 'FAIL: tz probe before any tzset differs'
mutate tz_strftime_s_uses_gmtoff ours libc/patches/0006-strftime-z-darwin.patch 's/val = __ls_tz_mktime(&copy);/val = __tm_to_secs(tm) - tm->__tm_gmtoff;/' 'FAIL: tz probe seconds of a hand-filled tm differs'
mutate tz_strftime_s_ignores_isdst ours libc/patches/0006-strftime-z-darwin.patch 's/val = __ls_tz_mktime(&copy);/copy.tm_isdst = -1; val = __ls_tz_mktime(\&copy);/' 'FAIL: tz probe seconds of a hand-filled tm differs'
mutate tz_env_read_unlocked ours libc/glue/tz.c 's/^\tlibsystem_[unlock]*(&__env_lock_word);$/\t(void)0;/' 'FAIL: tz probe setenv races differs'
mutate tz_env_writes_unlocked ours libc/patches/0004-env-one-rm-add.patch 's/^+\(\t\)libsystem_[unlock]*(&__env_lock_word);/+\1(void)0;/' 'FAIL: tz probe setenv races differs'
mutate tz_unsetenv_unlocked ours libc/patches/0004-env-one-rm-add.patch '/^+++ b\/src\/env\/unsetenv.c/,$s/^+\(\t\)libsystem_[unlock]*(&__env_lock_word);/+\1(void)0;/' 'FAIL: tz probe setenv races differs'
mutate tz_long_name_index ours libc/darling-patches/0002-tzparse-empty-dst-index.patch 's/stdlen + 1 == sizeof sp->chars/stdlen + 1 == 0/' 'long name after a leap table: rc 0 name of 511: tzname lengths 255 255, timezone 18000'
mutate tz_leap_dropped darling stdtime/FreeBSD/localtime.c 's/^\t\t\tcorr = lp->ls_corr;$/\t\t\tcorr = 0;/' 'FAIL: tz probe crafted file leap differs'
mutate tz_second_60_dropped darling stdtime/FreeBSD/localtime.c 's/(rem % SECSPERMIN) + hit;/(rem % SECSPERMIN);/' 'FAIL: tz probe crafted file leap differs'
mutate tz_isdst_unchecked darling stdtime/FreeBSD/localtime.c 's/if (ttisp->tt_isdst != 0 \&\& ttisp->tt_isdst != 1)$/if (0)/' 'FAIL: tz probe crafted file isdst2 differs'
mutate tz_type_index_unchecked darling stdtime/FreeBSD/localtime.c 's/if (sp->types\[i\] >= sp->typecnt)$/if (0)/' 'FAIL: tz probe crafted file type200 differs'
mutate tz_unsorted_accepted darling stdtime/FreeBSD/localtime.c 's/if (sp->ats\[i\] > sp->ats\[i + 1\]) {/if (0) {/' 'FAIL: tz probe crafted file unsorted differs'
mutate tz_abbr_not_scrubbed darling stdtime/FreeBSD/localtime.c 's/sp->chars\[i\] = TZ_ABBR_ERR_CHAR;/(void)0;/' 'FAIL: tz probe crafted file abbrchar differs'
# variants: builds with one thing changed on purpose, for behaviour no normal process shows
variant() { # name [file sed-expression]...: builds it and sets VR to its root
	local M="$D/mut/$RUN/$1" n="$1" f; shift
	mkdir -p "$M/src" "$M/root/usr/lib" "$M/root/app"; cp -R "$LS/." "$M/src/"; cp -R "$R/app/." "$M/root/app/"
	while [ $# -gt 0 ]; do
		f="$M/src/$1"; cp "$f" "$f.orig"; sed -i '' -e "$2" "$f"
		cmp -s "$f" "$f.orig" && die "variant $n: the change to $1 changed nothing"
		rm -f "$f.orig"; shift 2
	done
	DARLING_LIBC="$DL" MUSL_UNPINNED=1 "$M/src/build.sh" "$M/src" "$M/out" > "$M.log" 2>&1 || die "variant $n does not build"
	cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"; VR="$(cd "$M/root" && pwd -P)"
}
# setugid: a path or a name with a dot in TZ is ignored, a plain zone name is not. getpid stands in for issetugid (nonzero).
FORCE=(libc/shim/bits/syscall.h 's/#define __NR_issetugid 327/#define __NR_issetugid 20/')
tz_of() { run_ours "$1" tz_probe "$2"; [ "$rc" = 0 ] && sed 1d "$D/ours.out"; }
check_setugid() { # root
	local root="$1" unset t v
	unset="$(tz_of "$root" -unset)" || return 1
	for t in /usr/share/zoneinfo/Pacific/Kiritimati :/usr/share/zoneinfo/Pacific/Kiritimati ../zoneinfo/Pacific/Kiritimati; do
		v="$(tz_of "$root" "$t")" || { echo "setugid: TZ=$t: the guest did not run"; return 1; }
		[ "$v" = "$unset" ] || { echo "setugid: TZ=$t did not give the default zone"; return 1; }
	done
	[ "$(tz_of "$root" Europe/Berlin | grep -c 'zone "CEST"')" -gt 0 ] || { echo "setugid: TZ=Europe/Berlin is not read"; return 1; }
}
variant tz_setugid "${FORCE[@]}"
check_setugid "$VR" || die "the forced setugid build"
if check_setugid "$R" > /dev/null; then die "a normal process is taken for setugid"; fi
variant tz_setugid_ignored "${FORCE[@]}" libc/glue/tz.c 's/return __syscall(SYS_issetugid) != 0;/return 0;/'
if why="$(check_setugid "$VR")"; then die "mutation 'tz_setugid_ignored' survived"; fi
case "$why" in *"did not give the default zone"*) ;; *) die "mutation 'tz_setugid_ignored' failed for another reason: $why" ;; esac
echo "ok: with issetugid nonzero a path or a dotted TZ gives the default zone and Europe/Berlin is still read; a normal process reads them all; mutation 'tz_setugid_ignored' (always 0) is caught"
# a new default zone is noticed with TZ unset: a build whose TZDEFAULT is a scratch link that is swapped to an older file
SW="$D/work/swap-$RUN"
check_swap() { # root: built with TZDEFAULT "$SW/localtime"
	local root="$1" g
	cp /usr/share/zoneinfo/Asia/Tokyo "$SW/old"; cp /usr/share/zoneinfo/Pacific/Kiritimati "$SW/new"; touch -t 200001010000 "$SW/new"
	ln -sfn "$SW/old" "$SW/localtime"; : > "$SW/out"
	limit env -i "$T/launch" --root "$root" "$T/dyld" "$root/app/tz_probe" -swap < "$SW/go" > "$SW/out" 2>&1 &
	g=$!
	exec 9> "$SW/go"
	for _ in $(seq 200); do [ -s "$SW/out" ] && break; sleep 0.1; done
	ln -sfn "$SW/new" "$SW/localtime"; echo go >&9; exec 9>&-
	wait "$g" || return 1
	[ "$(sed -n 1p "$SW/out" | grep -c ' JST ')$(sed -n 2p "$SW/out" | grep -c ' +14 ')" = 11 ]
}
mkdir -p "$SW"; mkfifo "$SW/go"
DEF="s|-DTZDIR=|-DTZDEFAULT='\"$SW/localtime\"' -DTZDIR=|"
variant tz_default_link libc/build_libc.sh "$DEF"
check_swap "$VR" || die "a swapped default zone link is not noticed: $(cat "$SW/out")"
variant tz_default_stat libc/build_libc.sh "$DEF" libc/build_libc.sh 's|-DTZDIR=|-Dlstat=stat -DTZDIR=|'
if check_swap "$VR"; then die "mutation 'tz_default_stat' survived"; fi
[ "$(grep -c ' JST ' "$SW/out")" = 2 ] || die "mutation 'tz_default_stat' failed for another reason: $(cat "$SW/out")"
echo "ok: with TZ unset a swapped default zone link is read again; mutation 'tz_default_stat' (stat for lstat) is caught"
# three checks outside the probes must fail too: the export list, the fixup check and the pin of the fetched sources
M="$D/mut/$RUN/tz_hidden_symbols"; mkdir -p "$M/src"; cp -R "$LS/." "$M/src/"
sed -i '' 's/ -Wl,-exported_symbols_list,"$OUT\/exports.txt"//' "$M/src/build.sh"
DARLING_LIBC="$DL" "$M/src/build.sh" "$M/src" "$M/out" > "$M.log" 2>&1 || die "mutation tz_hidden_symbols does not build"
if exports_match "$M/out/libSystem.B.dylib"; then die "mutation 'tz_hidden_symbols' survived the export check"; fi
echo "ok: mutation 'tz_hidden_symbols' is caught (without the export list the zone code's other names are visible)"
M="$D/mut/$RUN/tz_static_tzname"; mkdir -p "$M/src"; cp -R "$LS/." "$M/src/"
sed -i '' 's/^for pf in "$HERE"\/darling-patches\/\*\.patch; do .*$/:/' "$M/src/libc/build_libc.sh"
DARLING_LIBC="$DL" "$M/src/build.sh" "$M/src" "$M/out" > "$M.log" 2>&1 || die "mutation tz_static_tzname does not build"
if no_fixups "$M/out/libSystem.B.dylib"; then die "mutation 'tz_static_tzname' survived the fixup check"; fi
echo "ok: mutation 'tz_static_tzname' is caught (the unpatched tzname initialiser needs rebase fixups)"
P="$D/mut/$RUN/tz_pin"; mkdir -p "$P"; cp -R "$DL" "$P/moved"; cp -R "$DL" "$P/edited"
git -C "$P/moved" -c core.hooksPath=/dev/null -c commit.gpgsign=false -c user.name=probe -c user.email=probe@invalid commit -q --allow-empty -m moved
echo >> "$P/edited/stdtime/FreeBSD/localtime.c"
for t in moved edited; do
	if "$LS/libc/fetch_darling.sh" "$P/$t" > /dev/null 2>&1; then die "a $t darling-Libc checkout passed the pin check"; fi
done
sed 's/ || { echo "FAIL: $DIR is not at $SHA; move it away"; exit 1; }/ || true/; s/\[ -z "$changed" \] \&\& //' "$LS/libc/fetch_darling.sh" > "$P/fetch_darling.sh"
cmp -s "$LS/libc/fetch_darling.sh" "$P/fetch_darling.sh" && die "the pin mutation changed nothing"
for t in moved edited; do bash "$P/fetch_darling.sh" "$P/$t" > /dev/null 2>&1 || die "mutation tz_pin_unchecked: the probe still refuses the $t checkout"; done
echo "ok: a darling-Libc checkout at another commit or with an edited file is refused, and the script without those checks would take both"
echo "libc PASS"
