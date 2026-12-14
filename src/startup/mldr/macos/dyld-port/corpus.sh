#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The CLI corpus (libc/corpus/*.c): each program built with our headers and libSystem and with the host's, run through the ported dyld,
# stdout, stderr and status compared, then mutation probes (rows from macOS 26.1; getopt wording is the host's). Run after libc.sh; env OUT, MUSL.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/corpus" # only ever written, never deleted
LS="$REPO/src/startup/mldr/macos/libsystem"
export MUSL="${MUSL:-$REPO/build-macos/musl}"
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
mkdir -p "$D/ls" "$D/root/usr/lib" "$D/root/app" "$D/ref" "$D/work"
R="$(cd "$D/root" && pwd -P)"
. "$HERE/lib_d0.sh"
"$LS/build.sh" "$LS" "$D/ls"
cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
PROGS="gwc genv gsortcfg randprobe optprobe"
for p in $PROGS; do
	guest "$R/app/$p" "$HERE/libc/corpus/$p.c"
	ref_build "$D/ref/$p" "$HERE/libc/corpus/$p.c"
	[ "$(otool -L "$R/app/$p" | tail -n +2 | wc -l | tr -d ' ')" = 1 ] || die "$p has other dependencies"
done
echo "ok: built the corpus programs against our headers and our libSystem, and host references from the same sources"

W="$D/work"
printf '30 5 200\nbanana\n  17 apples\n\n\tx  y\n' > "$W/mixed.txt"
printf 'no trailing newline\nlast 12' > "$W/nonl.txt"
: > "$W/empty.txt"
printf 'dash file\n' > "$W/-l"
mkdir -p "$W/sub"

# crow ARGV0 LABEL PROG ARGS: argv[0] is the same string on both sides (a symlink to the guest for ours, perl exec with an argv[0] of its own for the host), stdin from $IN
IN=/dev/null
crow() {
	local root="$CROOT" a0="$1" label="$2" prog="$3"; shift 3; rc=0
	ln -sf "$root/app/$prog" "$W/$a0"
	(cd "$W" && limit env -i LIBC_T=abc "$T/launch" --root "$root" "$T/dyld" "$a0" "$@" < "$IN" > "$D/ours.out" 2> "$D/ours.err") || rc=$?
	echo "$rc" > "$D/ours.rc"; rc=0
	(cd "$W" && limit env -i LIBC_T=abc perl -e 'exec {shift} @ARGV' "$D/ref/$prog" "$a0" "$@" < "$IN" > "$D/ref.out" 2> "$D/ref.err") || rc=$?
	echo "$rc" > "$D/ref.rc"
	for k in out err rc; do
		cmp -s "$D/ours.$k" "$D/ref.$k" || { echo "FAIL: $label differs on $k"; diff "$D/ref.$k" "$D/ours.$k" | head -10; return 1; }
	done
}
corpus_rows() {
	CROOT="$1"
	crow gwc "gwc no flags" gwc mixed.txt || return 1
	crow gwc "gwc bundled flags and a total" gwc -lw mixed.txt nonl.txt || return 1
	crow gwc "gwc separate flags" gwc -c -L mixed.txt || return 1
	crow gwc "gwc unknown option" gwc -z mixed.txt || return 1
	crow gwc "gwc bad option inside a bundle, rescanned after optreset" gwc -l -zl -q mixed.txt || return 1
	crow gwc "gwc two bad options in one bundle" gwc -zq || return 1
	crow gwc "gwc missing argument" gwc -t || return 1
	crow gwc "gwc missing argument after a bundle" gwc -lt || return 1
	crow gwc "gwc option arguments" gwc -t Title -lc mixed.txt || return 1
	crow gwc "gwc attached option argument" gwc -tAttached -w nonl.txt || return 1
	crow gwc "gwc -- ends the options" gwc -- -l || return 1
	crow gwc "gwc operand before an option is not permuted" gwc mixed.txt -w || return 1
	crow gwc "gwc lone dash is an operand" gwc - || return 1
	crow gwc "gwc missing file" gwc -l nothere.txt || return 1
	crow sub/gwc "gwc argv[0] with a directory" gwc -z || return 1
	crow optprobe "getopt: a lone - is the option - when the string lists it" optprobe -lw - -l || return 1
	crow optprobe "getopt: a lone - ends the options otherwise" optprobe lw -l - -w || return 1
	crow optprobe "getopt: a lone - as an option argument" optprobe l: -l - || return 1
	crow optprobe "getopt: an unlisted lone - after an option" optprobe a: -a - -b || return 1
	IN="$W/mixed.txt"; crow gwc "gwc stdin" gwc -lwc || return 1
	IN="$W/empty.txt"; crow gwc "gwc empty stdin" gwc || return 1
	IN="$W/nonl.txt"; crow gwc "gwc stdin without a final newline" gwc -wL || return 1
	IN=/dev/null
	awk 'BEGIN { for (i = 0; i < 100000; i++) printf "%d item %d\n", (i * 7919) % 100003, i }' > "$W/sortbig.txt"
	printf 'pear\n10 ten\n9 nine\napple\n  5 five\n-3 minus\nbanana\n10 ten\n' > "$W/sortmix.txt"
	crow gsortcfg "gsortcfg text order" gsortcfg sortmix.txt || return 1
	crow gsortcfg "gsortcfg reversed" gsortcfg -r sortmix.txt || return 1
	crow gsortcfg "gsortcfg numeric, with the thunk flag" gsortcfg -n sortmix.txt || return 1
	crow gsortcfg "gsortcfg numeric reversed" gsortcfg -nr sortmix.txt || return 1
	crow gsortcfg "gsortcfg 100000 lines" gsortcfg -n sortbig.txt || return 1
	crow gsortcfg "gsortcfg 100000 lines reversed" gsortcfg -r sortbig.txt || return 1
	crow gsortcfg "gsortcfg one line" gsortcfg nonl.txt || return 1
	crow gsortcfg "gsortcfg two lines" gsortcfg -r mixed.txt || return 1
	crow gsortcfg "gsortcfg no lines" gsortcfg empty.txt || return 1
	crow gsortcfg "gsortcfg missing argument" gsortcfg -s || return 1
	for seed in 1 7 0 2147483647 4294967295; do crow gsortcfg "gsortcfg -s $seed" gsortcfg -s $seed sortmix.txt || return 1; done
	crow gsortcfg "gsortcfg -s 5 over 100000 lines" gsortcfg -s 5 sortbig.txt || return 1
	crow randprobe "rand checkpoints for nine seeds" randprobe || return 1
	crow genv "genv set, get and print" genv -s G_A:1 -g G_A -p || return 1
	crow genv "genv overwrite 0 and 1" genv -s G_A:1 -k G_A:2 -g G_A -s G_A:3 -g G_A -k G_NEW:x -g G_NEW || return 1
	crow genv "genv unset of an absent name and of a launch variable" genv -u G_NONE -u LIBC_T -g LIBC_T -g LIBC_E -p || return 1
	crow genv "genv EINVAL for an empty name and a name with =" genv -s :x -s a=b:x -k a=b:x -u a=b -u '' || return 1
	crow genv "genv an empty value" genv -s G_E: -g G_E -p || return 1
	crow genv "genv 200 sets and 100 unsets" genv -b 200 -B 200 -p || return 1
	crow genv "genv growth, unset and growth again" genv -b 40 -B 40 -b 120 -u G_B3 -s G_B7:short -p || return 1
}
MUT_CHECK=corpus_rows
corpus_rows "$R" || die "the corpus rows"
nm -m "$D/ls/libSystem.B.dylib" | grep -E "external _qsort_r$" | grep -qv weak || die "qsort_r in the dylib is not our strong definition"
echo "ok: gwc, genv, gsortcfg and randprobe (flags and bundles, getopt errors, optreset, argv[0] forms, environment edits, sorting with a context and seeded shuffles, rand checkpoints): stdout, stderr and status equal the host's; qsort_r is ours and not weak"

RUN="$(date +%Y%m%d-%H%M%S)-$$"
mkdir -p "$D/mut/$RUN"
mutate getopt_wording_unix ours libc/patches/0003-getopt-darwin.patch 's/illegal option -- /unrecognized option: /'
mutate getopt_optreset_ignored ours libc/patches/0003-getopt-darwin.patch 's/^+\tif (__optreset) {/+\tif (0 \&\& __optreset) {/'
mutate getopt_dashdash_continues musl src/misc/getopt.c "s/if (argv\[optind\]\[1\] == '-' && !argv\[optind\]\[2\])/if (0)/"
mutate getopt_colon_ignored musl src/misc/getopt.c "s/if (optstring\[0\] == ':') return ':';//"
mutate putc_owner_bad_address ours libc/shim/pthread_impl.h 's/^#define __pthread_self() .*/#define __pthread_self() ((struct pthread *)16)/'
mutate getopt_lone_dash_always_ends ours libc/patches/0003-getopt-darwin.patch "s/ \\&\\& !strchr(optstring, '-')//"
mutate setenv_overwrite_ignored musl src/env/setenv.c 's/if (!overwrite && getenv(var)) return 0;/(void)overwrite;/'
mutate setenv_einval_dropped musl src/env/setenv.c 's/ || var\[l1\]) {/) {/'
mutate unsetenv_hole musl src/env/unsetenv.c 's/\*eo++ = \*e;/eo++;/'
mutate qsort_r_args_swapped ours libc/glue/qsort_r.c 's/return t->cmp(t->ctx, a, b);/return t->cmp((void *)a, b, t->ctx);/'
mutate rand_multiplier ours libc/glue/rand.c 's/\* 16807 %/* 48271 %/'
mutate rand_zero_state ours libc/glue/rand.c 's/state = 123459876;/state = 1;/'
mutate lctrans_null ours libc/glue/glue.c 's/__lctrans_cur(const char \*msg) { return msg; }/__lctrans_cur(const char *msg) { return 0; }/'
echo "corpus PASS"
