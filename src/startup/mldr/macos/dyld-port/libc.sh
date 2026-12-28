#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Real C programs built against OUR headers and libSystem run through the ported dyld, diffed (stdout, stderr, status) against
# the same sources on the host libSystem, plus own checks and mutation probes. Needs run.sh's $OUT/test/{launch,dyld}; env OUT, MUSL.
set -euo pipefail
exec 3>&2 # the kill check reports here: mutation runs redirect stderr
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/../libsystem/libc/shared_cache.sh"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/libc" # copies of signed files are removed first, everything else is overwritten
LS="$REPO/src/startup/mldr/macos/libsystem"
export MUSL="${MUSL:-$REPO/build-macos/musl}"
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
limit() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }
mkdir -p "$D/ls" "$D/root/usr/lib" "$D/root/app" "$D/ref" "$D/work"
R="$(cd "$D/root" && pwd -P)"
sign() { codesign -s - -f "$@" 2> /dev/null; }

# --- build: our libSystem, and every test program twice (our headers + our libSystem, host defaults + host libSystem)
"$LS/build.sh" "$LS" "$D/ls"
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
RES="$(clang -print-resource-dir)/include"
guest() { # out source [extra clang flags]: no platform header or library is read
	local out="$1" src="$2"; shift 2
	clang -arch arm64 -O1 -Wall -Wno-unused-value -Wno-format-truncation -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains \
		-L"$LS" -lSystem "$@" "$src" -o "$out"
	sign "$out"
}
ref_build() { # out source: the same probe against the platform's own libSystem, the reference
	# the reference runs the same arm64 probe natively, so it takes the guest arch, not $HOST_ARCH
	clang -arch arm64 -O1 -Wall -Wno-unused-value -Wno-format-truncation "$2" -o "$1"; sign "$1" # arch-lint: guest
}
for p in wcsort printf_conf malloc_stress libc_misc tty_probe strerr_probe; do
	guest "$R/app/$p" "$HERE/libc/$p.c"
	ref_build "$D/ref/$p" "$HERE/libc/$p.c"
done
# the guests name only our libSystem, and the platform headers were not used
for p in wcsort printf_conf malloc_stress libc_misc tty_probe strerr_probe; do
	[ "$(otool -L "$R/app/$p" | tail -n +2 | wc -l | tr -d ' ')" = 1 ] && otool -L "$R/app/$p" | grep -q '^	/usr/lib/libSystem.B.dylib ' || { echo "FAIL: $p has other dependencies"; exit 1; }
done
echo "ok: built 6 programs against our headers and our libSystem (one dependency each), and 6 host references from the same sources"

# --- run helpers: a fixed environment and directory, so the two builds see the same world
rc=0
run_ours() { # root prog args...
	local root="$1" prog="$2"; shift 2; rc=0
	(cd "$D/work" && limit env -i LIBC_T=abc LIBC_E= ${XENV[@]+"${XENV[@]}"} "$T/launch" --root "$root" "$T/dyld" "$root/app/$prog" "$@" < /dev/null > "$D/ours.out" 2> "$D/ours.err") || rc=$?
	echo "$rc" > "$D/ours.rc"
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6; }
}
run_ref() { # prog args...
	local prog="$1"; shift; rc=0
	(cd "$D/work" && limit env -i LIBC_T=abc LIBC_E= ${XENV[@]+"${XENV[@]}"} "${REFDIR:-$D/ref}/$prog" "$@" < /dev/null > "$D/ref.out" 2> "$D/ref.err") || rc=$?
	echo "$rc" > "$D/ref.rc"
}
XENV=()
die() { echo "FAIL: $*"; exit 1; }
same() { # root label prog args...: ours and the host reference agree on stdout, stderr and exit status
	local root="$1" label="$2" prog="$3"; shift 3
	run_ours "$root" "$prog" "$@"; run_ref "$prog" "$@"
	# a probe that reports FAIL (or the self-checking ones exiting nonzero) on either side is a broken probe or host, not a match
	if grep -q '^FAIL' "$D/ref.out" "$D/ref.err"; then echo "FAIL: $label: the host run itself reports FAIL (harness error)"; grep -h '^FAIL' "$D/ref.out" "$D/ref.err" | head -5; return 1; fi
	if grep -q '^FAIL' "$D/ours.out" "$D/ours.err"; then echo "FAIL: $label: our run reports FAIL"; grep -h '^FAIL' "$D/ours.out" "$D/ours.err" | head -5; return 1; fi
	case "$prog" in malloc_stress|strerr_probe) [ "$(cat "$D/ref.rc")" = 0 ] || { echo "FAIL: $label: the host run exits $(cat "$D/ref.rc") (harness error)"; return 1; }
		[ "$(cat "$D/ours.rc")" = 0 ] || { echo "FAIL: $label: our run exits $(cat "$D/ours.rc")"; return 1; } ;; esac
	for k in out err rc; do
		cmp -s "$D/ours.$k" "$D/ref.$k" || { echo "FAIL: $label differs on $k"; diff "$D/ref.$k" "$D/ours.$k" | head -10; return 1; }
	done
}
# the programs' own sizes: a 'missing' result would also compare equal, so each run must have produced output
nonempty() { [ -s "$D/ours.out" ] || [ -s "$D/ours.err" ] || die "$1 produced no output at all"; }

# --- inputs
W="$D/work"
printf '30\n5\n200\nbanana\n  17 apples\napple\n\n-4\n20\nzebra  crossing\n9\n' > "$W/mixed.txt"
printf 'no trailing newline\nlast 12' > "$W/nonl.txt"
: > "$W/empty.txt"
awk 'BEGIN { s = 1; for (i = 0; i < 6000; i++) { s = (s * 1103515245 + 12345) % 2147483648; printf "%d line %d\n", s % 100000, i } }' > "$W/big.txt"
printf '99999999999999999999\n-99999999999999999999\n7\n' > "$W/range.txt"
python3 -I -c "print('x' * 5000 + ' y')" > "$W/long.txt"

check_all() { # root: the positive suite against one libSystem root; nonzero on the first failed check
	local root="$1"
	same "$root" "wcsort mixed" wcsort mixed.txt || return 1; nonempty "wcsort mixed"
	XENV=(WCSORT_NUMERIC=1 WCSORT_NOTE=numeric); same "$root" "wcsort numeric" wcsort mixed.txt || return 1; XENV=()
	same "$root" "wcsort no trailing newline" wcsort nonl.txt || return 1
	same "$root" "wcsort empty" wcsort empty.txt || return 1
	same "$root" "wcsort big" wcsort big.txt || return 1
	same "$root" "wcsort range" wcsort range.txt || return 1
	same "$root" "wcsort long line" wcsort long.txt || return 1
	same "$root" "wcsort missing file" wcsort nothere.txt || return 1
	same "$root" "wcsort usage" wcsort || return 1
	same "$root" "printf conformance" printf_conf || return 1; nonempty "printf"
	same "$root" "malloc stress" malloc_stress || return 1
	same "$root" "libc misc" libc_misc "$W" first || return 1
	same "$root" "strerror table (own wording, kept conventional texts)" strerr_probe "$HERE/libc/strerror_kept.tsv" || return 1
	while IFS="$(printf '\t')" read -r n txt; do # every kept row is in the documented table, with its text
		grep -qF "| $n | E" "$HERE/../PROVENANCE.md" && grep -qF "| $txt |" "$HERE/../PROVENANCE.md" || { echo "strerror kept $n is not in PROVENANCE.md"; return 1; }
	done < "$HERE/libc/strerror_kept.tsv"
	grep -q "^entries 108 distinct, kept 27, unknown format ok, status 0$" "$D/ours.out" || { echo "strerror table checks: $(cat "$D/ours.out")"; return 1; }
	run_ours "$root" strerr_probe "$HERE/libc/strerror_kept.tsv" "$HERE/libc/strerror_own.tsv" # our golden wording: ours only, never the host
	grep -q "^own 81 status 0$" "$D/ours.out" || { echo "strerror own wording differs from strerror_own.tsv: $(cat "$D/ours.out")"; return 1; }
	same "$root" "libc misc, exit status 9" libc_misc "$W" first second || return 1
	# a pseudo terminal: isatty, the line buffering of stdout and the order against direct writes, byte for byte
	local pr po
	pr="$(cd "$D/work" && limit python3 -I "$HERE/libc/pty_run.py" "$D/ref/tty_probe")"
	po="$(cd "$D/work" && limit python3 -I "$HERE/libc/pty_run.py" "$T/launch" --root "$root" "$T/dyld" "$root/app/tty_probe")"
	case "$po" in *" -9") echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6 ;; esac
	[ "$pr" = "$po" ] && case "$pr" in *"isatty 1 1 1"*) ;; *) false ;; esac || { echo "tty_probe on a pty differs: host $pr / ours $po"; return 1; }
	return 0
}

echo "== D0: ours against the host (stdout, stderr, exit status)"
check_all "$R" || die "the positive suite"
echo "ok: wcsort (9 inputs incl. 6000 lines, a 5000 byte line, a missing file, usage), printf (about 40 formats incl. %e %f %g and snprintf truncation), malloc stress (60000 mixed operations), strings, strtol, qsort, ctype, setjmp, atexit, FILE I/O and program variables: identical stdout, stderr and status"
grep -q "stdout without newline at exit" "$D/ours.out" || die "the final unflushed stdout text did not arrive: exit does not flush"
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
dyld_info -fixups "$D/ls/libSystem.B.dylib" | sed -n '/segment/,$p' | tail -n +2 | grep -q . && die "the libSystem has rebase or bind fixups; the in-launcher mapper cannot load it"
echo "ok: libSystem.B.dylib carries no rebase or bind fixups (the in-launcher mapper has no such step)"
[ "$(nm -gU "$D/ls/libSystem.B.dylib" | awk '{print $3}' | LC_ALL=C sort | tr '\n' ' ')" = "$(python3 -I "$LS/tbd_symbols.py" "$LS/libSystem.tbd" | LC_ALL=C sort | tr '\n' ' ')" ] || die "the dylib's exports differ from libSystem.tbd"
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
mutate() { # name where file sed-expression: where is ours (this repo's libsystem dir) or musl (the fetched tree)
	local name="$1" where="$2" file="$3" expr="$4" M="$D/mut/$RUN/$1"
	mkdir -p "$M/root/usr/lib" "$M/root/app"
	local src="$M/src" mus="$MUSL"
	mkdir -p "$src"; cp -R "$LS/." "$src/"
	if [ "$where" = musl ]; then
		mus="$M/musl"; mkdir -p "$mus"; for d in src include arch tools; do copy_tree "$MUSL/$d" "$mus/$d"; done
		cp "$mus/$file" "$mus/$file.orig"; sed -i '' -e "$expr" "$mus/$file"
		cmp -s "$mus/$file" "$mus/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	else
		cp "$src/$file" "$src/$file.orig"; sed -i '' -e "$expr" "$src/$file"
		cmp -s "$src/$file" "$src/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	fi
	rm -f "$src/$file.orig" 2> /dev/null || true # a copy this function made
	MUSL="$mus" MUSL_UNPINNED=1 "$src/build.sh" "$src" "$M/out" > "$M/build.log" 2>&1 || { echo "FAIL: mutation $name does not build (a probe error, not a catch)"; tail -5 "$M/build.log"; exit 1; }
	rm -f "$M/root/usr/lib/libSystem.B.dylib"; cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"
	rm -rf "$M/root/app"; cp -R "$R/app/." "$M/root/app/"
	local mr; mr="$(cd "$M/root" && pwd -P)"
	if { check_all "$mr" && check_ours "$mr"; } > "$M.log" 2>&1; then echo "FAIL: mutation '$name' survived the suite"; exit 1; fi
	echo "ok: mutation '$name' is caught ($(head -1 "$M.log" | cut -c1-90))"
}
check_all "$R" > /dev/null && check_ours "$R" > /dev/null || die "the unmutated suite fails"
mutate realloc_too_small ours libsystem_malloc.c 's/^\tvoid \*q = malloc(n);$/\tvoid *q = malloc(n \/ 2 + 1);/'
# caught only by the malloc stress row's own errno checks, which the host-side FAILs used to mask
mutate calloc_overflow_no_errno ours libsystem_malloc.c 's/if (__builtin_mul_overflow(n, m, \&total)) { \*__error() = 12; return 0; }/if (__builtin_mul_overflow(n, m, \&total)) { return 0; }/'
# a FAIL printed by the probe itself, on the host and on ours alike, must still turn the row red
PF="$D/mut/$RUN/probe_fail"; mkdir -p "$PF/root/app" "$PF/ref"
sed 's/^\tfree(NULL);$/\tCHECK(0, "planted");/' "$HERE/libc/malloc_stress.c" > "$PF/malloc_stress.c"
cmp -s "$PF/malloc_stress.c" "$HERE/libc/malloc_stress.c" && die "the probe_fail mutation changed nothing"
guest "$PF/root/app/malloc_stress" "$PF/malloc_stress.c"
ref_build "$PF/ref/malloc_stress" "$PF/malloc_stress.c"
pfr="$(cd "$PF/root" && pwd -P)"; mkdir -p "$pfr/usr/lib"; rm -f "$pfr/usr/lib/libSystem.B.dylib"; cp "$R/usr/lib/libSystem.B.dylib" "$pfr/usr/lib/"
if REFDIR="$PF/ref" same "$pfr" "malloc stress (planted FAIL on both sides)" malloc_stress > "$PF.log" 2>&1; then die "a FAIL printed on both sides passed the row"; fi
grep -q "host run itself reports FAIL" "$PF.log" || die "the planted FAIL was not rejected as a host harness error: $(head -2 "$PF.log")"
echo "ok: a FAIL line printed by the probe on both sides is rejected ($(head -1 "$PF.log" | cut -c1-90))"
mutate qsort_direction musl src/stdlib/qsort.c 's/if(cmp(lf, rt, arg) >= 0) {/if(cmp(lf, rt, arg) <= 0) {/'
mutate strtol_overflow musl src/internal/intscan.c 's/if (y>=lim) {/if (y>lim) {/'
mutate printf_left_pad musl src/stdio/vfprintf.c 's/if (fl \& (LEFT_ADJ | ZERO_PAD) || l >= w) return;/if (fl \& (ZERO_PAD) || l >= w) return;/'
mutate printf_p_null ours libc/patches/0001-printf-darwin-output.patch 's/^+\t\t\tfl |= ALT_FORM | ALT_FORM_ALWAYS;/+\t\t\tfl |= ALT_FORM;/'
mutate malloc_alignment ours libsystem_malloc.c 's/\*rounded = (need + 15) \& ~(size_t)15;/*rounded = (need + 7) \& ~(size_t)7;/'
mutate calloc_not_zeroed ours libsystem_malloc.c 's/if (((struct blk \*)p - 1)->state != ST_BIG) memset(p, 0, total);/(void)total;/'
mutate realloc_no_copy ours libsystem_malloc.c 's/^\tmemcpy(q, p, have < n ? have : n);$/\t(void)have;/'
mutate double_free_undetected ours libsystem_malloc.c 's/if (b->state == ST_FREE) heap_die(.*$/(void)0;/'
mutate big_never_unmapped ours libsystem_malloc.c 's/^\t\tmunmap(b, b->size + sizeof \*b);$/\t\t(void)b;/'
mutate exit_no_flush ours libsystem_dyld.c 's/^\t__stdio_exit();$/\t(void)0;/'
mutate environ_not_set ours libc/glue/glue.c 's/NXArgc = argc; NXArgv = argv; environ = envp;/NXArgc = argc; NXArgv = argv;/'
mutate isatty_never ours libc/glue/glue.c 's/return ioctl(fd, TIOCGETA, termios) == 0;/return 0;/'
mutate tiocgeta_wrong ours libc/shim/bits/ioctl.h 's/0x40487413/0x40487414/'
mutate fopen_no_trunc ours libc/shim/bits/fcntl.h 's/#define O_TRUNC 0x400/#define O_TRUNC 0x40000000/'
mutate longjmp_x29 ours libc/glue/setjmp.s 's/^\tldp x29, x30, \[x0, #80\]$/\tldr x30, [x0, #88]/'
mutate longjmp_x19 ours libc/glue/setjmp.s 's/^\tldp x19, x20, \[x0\]$/\tnop/'
mutate longjmp_x27 ours libc/glue/setjmp.s 's/^\tldp x27, x28, \[x0, #64\]$/\tnop/'
mutate longjmp_d8 ours libc/glue/setjmp.s 's/^\tldp d8, d9, \[x0, #104\]$/\tnop/'
mutate isatty_always ours libc/glue/glue.c 's/return ioctl(fd, TIOCGETA, termios) == 0;/return 1;/'
mutate guard_constant ours libc/glue/glue.c 's/if (getentropy_(&__stack_chk_guard, sizeof __stack_chk_guard)) die/__stack_chk_guard = 0x1234; if (0) die/'
mutate setjmp_sp ours libc/glue/setjmp.s 's/^\tmov sp, x2$/\tnop/'
mutate strerror_dropped ours libc/glue/strerror.c 's/\[6\] = "[^"]*"/[6] = ""/'
mutate strerror_repeated ours libc/glue/strerror.c 's/\[15\] = "[^"]*"/[15] = "Device not present"/'
mutate strerror_kept_changed ours libc/glue/strerror.c 's/"Permission denied"/"Access refused"/'
mutate strerror_last_missing ours libc/glue/strerror.c 's/^\t\[107\] = .*$//'
mutate strerror_swap_own_6_15 ours libc/glue/strerror.c 's/\[6\] = "Device not present"/[6] = "Not a block device"/;s/\[15\] = "Not a block device"/[15] = "Device not present"/'
mutate strerror_swap_own_67_68 ours libc/glue/strerror.c 's/\[67\] = "Process limit reached"/[67] = "User limit reached"/;s/\[68\] = "User limit reached"/[68] = "Process limit reached"/'
mutate strerror_own_49_changed ours libc/glue/strerror.c 's/\[49\] = "Address not available"/[49] = "Address unavailable"/'
mutate strerror_own_0_changed ours libc/glue/strerror.c 's/\[0\] = "No error"/[0] = "Success"/'
mutate strerror_unknown_format ours libc/glue/strerror.c 's/"Unknown error: %d"/"Unknown error %d"/'
mutate longjmp_zero ours libc/glue/setjmp.s 's/^\tcsinc w0, w1, wzr, ne.*$/\tmov w0, w1/'
echo "libc PASS"
