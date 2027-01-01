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
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
PROGS="gwc genv gsortcfg randprobe gdate gcalc scanprobe optprobe"
rebuild_guests() { for p in $PROGS; do INC="$2" guest "$1/$p" "$HERE/libc/corpus/$p.c"; done; }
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
	(cd "$W" && limit env -i LIBC_T=abc TZ=UTC "$T/launch" --root "$root" "$T/dyld" "$a0" "$@" < "$IN" > "$D/ours.out" 2> "$D/ours.err") || rc=$?
	echo "$rc" > "$D/ours.rc"
	[ -z "${SKIP_REF:-}" ] || return 0
	local key; key="crow $IN $(cksum < "$IN") :: $(printf '%q ' "$a0" "$prog" "$@")"
	ref_get "$key" crow_ref "$a0" "$prog" "$@"
	verdict "$label" crow_ref "$a0" "$prog" "$@"
}
crow_ref() { # argv0 prog args...
	local a0="$1" prog="$2" r=0; shift 2
	(cd "$W" && ref_limit env -i LIBC_T=abc TZ=UTC perl -e 'exec {shift} @ARGV' "$D/ref/$prog" "$a0" "$@" < "$IN" > "$D/ref.out" 2> "$D/ref.err") || r=$?
	echo "$r" > "$D/ref.rc"
}
corpus_rows() {
	CROOT="$1"; IN=/dev/null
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
	crow optprobe "getopt: optarg cleared on a non-argument option" optprobe a:b -a val -b || return 1
	crow optprobe "getopt: an optional argument" optprobe ab:: -b -bfoo -b foo || return 1
	crow optprobe "getopt: optreset leaves optind where it is" optprobe --reset-at-2 ab -a -b || return 1
	crow optprobe "getopt: -: is not an option" optprobe a:b -: x || return 1
	own "getopt: a non-ASCII option character" $'c 63 optind 2 optopt 233 optarg (null)\nend optind 2' optprobe a -é || return 1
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
	QUIET=1 crow gsortcfg "gsortcfg no lines" gsortcfg empty.txt || return 1
	crow gsortcfg "gsortcfg records of 700 bytes" gsortcfg -w || return 1
	crow gsortcfg "gsortcfg missing argument" gsortcfg -s || return 1
	for seed in 1 7 0 2147483647 4294967295; do crow gsortcfg "gsortcfg -s $seed" gsortcfg -s $seed sortmix.txt || return 1; done
	crow gsortcfg "gsortcfg -s 5 over 100000 lines" gsortcfg -s 5 sortbig.txt || return 1
	crow randprobe "rand checkpoints for nine seeds" randprobe || return 1
	crow gdate "gdate struct tm, clock_t, time_t and CLOCKS_PER_SEC" gdate --layout || return 1
	crow gdate "gdate difftime" gdate --diff 1700000000 3 || return 1
	crow gdate "gdate difftime negative" gdate --diff -5 4000000000 || return 1
	local before after v
	before="$(date +%s)"; FRESH=1 SKIP_OUT=1 crow gdate "gdate --now" gdate --now || return 1; after="$(date +%s)"
	for f in ours ref; do
		v="$(cut -d' ' -f1 "$D/$f.out")"
		{ [ "$v" -ge $((before - 1)) ] && [ "$v" -le $((after + 1)) ] && [ "$(cut -d' ' -f2 "$D/$f.out")" = 1 ]; } || { echo "FAIL: gdate --now ($f) is $(cat "$D/$f.out") but the host clock read $before to $after"; return 1; }
	done
	local fmt="%Y-%m-%d %H:%M:%S %a %b %j %Z %z" e
	for e in 0 -1 1 59 3600 86399 86400 -86400 -2208988800 -2203977600 -2203891200 951782399 951782400 951868800 68256000 1330473600 1356998399 1388534400 \
		1582934400 1609459199 1609459200 1700000000 1234567890 1893456000 2147483647 2147483648 -2147483648 -2147483649 4107456000 4107542399 4107542400 \
		4294967296 8589934592 7258118400 32503680000 253402300799 100000000000 \
		1000000000000000000 9223372036854775807; do
		crow gdate "gdate epoch $e" gdate "$e" "$fmt" || return 1
	done
	crow gdate "gdate every letter of the corpus" gdate 1234567890 "%A %B %e %y %d %H %M %S %% %Y" || return 1
	for e in 1700000000 1514808000 1230768000 1609459199; do crow gdate "gdate other letters $e" gdate -n 256 $e "%C %D %F %G %g %h %I %p %r %R %T %U %u %V %W %w %c %x %X %s" || return 1; done
	crow gdate "gdate timegm of month 13" gdate --norm 123 13 1 0 || return 1
	crow gdate "gdate timegm of month -1" gdate --norm 123 -1 1 0 || return 1
	crow gdate "gdate timegm of month 25" gdate --norm 123 25 15 12 || return 1
	crow gdate "gdate timegm of day 0" gdate --norm 124 2 0 12 || return 1
	crow gdate "gdate timegm of hour -100" gdate --norm 124 0 1 -100 || return 1
	crow gdate "gdate timegm resets isdst and gmtoff" gdate --norm-set 126 0 1 0 || return 1
	crow gdate "gdate a buffer exactly full" gdate -n 11 1234567890 "%Y-%m-%d" || return 1
	crow gdate "gdate a buffer one byte short" gdate -n 10 1234567890 "%Y-%m-%d" || return 1
	crow gdate "gdate a one byte buffer" gdate -n 1 1234567890 "%Y" || return 1
	crow gdate "gdate an empty buffer" gdate -n 0 1234567890 "%Y" || return 1
	crow gdate "gdate an empty format" gdate 1234567890 "" || return 1
	crow gdate "gdate zeroed tm, tm_gmtoff and explicit tm_zone" gdate --zones || return 1
	crow scanprobe "sscanf over 57 format and input pairs" scanprobe || return 1
	own "sscanf of an unknown letter after a size modifier" 'sscanf %lk -> -1' scanprobe --letter || return 1
	own "sscanf %lc, %ls and printf %ls of a non-ASCII character" $'sscanf %lc -> -1 0\nsscanf %ls -> 1 233\nprintf %ls [é]\nlength 16\n' scanprobe --wide || return 1
	crow gcalc "gcalc precedence" gcalc "1 + 2 * 3" "(1+2)*3" "10 - 4 - 3" "2*3*4" "100 / 8 / 5" || return 1
	crow gcalc "gcalc unary minus and spaces" gcalc "-4/ 2" " - ( 3 + 4 ) * 2 " "1 - -1" "  7  " || return 1
	crow gcalc "gcalc fractions and exponents" gcalc "0.1 + 0.2" "3.5e1 - 1" "1e3 / 1e-3" ".5 * 4" || return 1
	crow gcalc "gcalc errors go through strerror_r" gcalc "1/0" "2 +" "(1" "1 2" "x" "" || return 1
	QUIET=1 crow gcalc "gcalc no arguments" gcalc || return 1
	crow genv "genv set, get and print" genv -s G_A:1 -g G_A -p || return 1
	crow genv "genv overwrite 0 and 1" genv -s G_A:1 -k G_A:2 -g G_A -s G_A:3 -g G_A -k G_NEW:x -g G_NEW || return 1
	crow genv "genv unset of an absent name and of a launch variable" genv -u G_NONE -u LIBC_T -g LIBC_T -g LIBC_E -p || return 1
	crow genv "genv EINVAL for an empty name, a name with =, and NULL" genv -s :x -s a=b:x -k a=b:x -u a=b -u '' -N || return 1
	crow genv "genv an empty value" genv -s G_E: -g G_E -p || return 1
	crow genv "genv set of a prefix of another name" genv -s G_AB:1 -s G_A:2 -g G_AB -p || return 1
	crow genv "genv environ put back after a setenv elsewhere" genv -S -p || return 1
	crow genv "genv 200 sets and 100 unsets" genv -b 200 -B 200 -p || return 1
	crow genv "genv growth, unset and growth again" genv -b 40 -B 40 -b 120 -u G_B3 -s G_B7:short -p || return 1
	crow genv "genv unset of a name that is there twice" genv -s G_D:1 -d G_D -s G_E:2 -d G_D -u G_D -g G_D -p || return 1
	FRESH=1 SKIP_OUT=1 crow gdate "gdate --cpu" gdate --cpu 3000000 || return 1
	for f in ours ref; do grep -q "^monotone 1 cpu_us [0-9]*$" "$D/$f.out" || { echo "FAIL: gdate --cpu ($f): $(cat "$D/$f.out")"; return 1; }; done
	local co cr
	co="$(awk '{print $4}' "$D/ours.out")"; cr="$(awk '{print $4}' "$D/ref.out")"
	{ [ "$co" -le $((cr * 4 + 50000)) ] && [ $((co * 4 + 50000)) -ge "$cr" ]; } || { echo "FAIL: clock() over the same loop: ours $co us, host $cr us"; return 1; }
	timed 1 3 "gdate sleep(1)" "sleep returned 0" gdate --sleep 1 || return 1
	timed 0.25 1.5 "gdate usleep(250000)" "usleep returned 0" gdate --usleep 250000 || return 1
	timed 1.2 6 "gdate usleep(1200000)" "usleep returned 0" gdate --usleep 1200000 || return 1
	timed 1.1 30 "gdate 1.1 s of CPU time by clock(), never backwards or jumping" "spun" gdate --spin 1100000 || return 1
}
own() { # LABEL WANT PROG ARGS: our run alone exits 0 and prints WANT
	local label="$1" want="$2" prog="$3"; shift 3
	SKIP_REF=1 crow "$prog" "$label" "$prog" "$@" || return 1
	[ "$(cat "$D/ours.rc")" = 0 ] && [ "$(cat "$D/ours.out")" = "${want%$'\n'}" ] || { echo "FAIL: $label: rc $(cat "$D/ours.rc"), printed [$(cat "$D/ours.out")]"; return 1; }
}
timed() { # MIN_S MAX_S LABEL WANT PROG ARGS: our run alone prints WANT and takes MIN_S to MAX_S seconds of wall time
	local lo="$1" hi="$2" label="$3" want="$4" prog="$5" t0 t1; shift 5
	t0="$(perl -MTime::HiRes=time -e 'printf "%.3f", time')"; SKIP_REF=1 crow "$prog" "$label" "$prog" "$@" || return 1; t1="$(perl -MTime::HiRes=time -e 'printf "%.3f", time')"
	[ "$(cat "$D/ours.out")" = "$want" ] || { echo "FAIL: $label printed [$(cat "$D/ours.out")], expected [$want]"; return 1; }
	perl -e '($a, $b, $lo, $hi) = @ARGV; exit(($b - $a >= $lo && $b - $a < $hi) ? 0 : 1)' "$t0" "$t1" "$lo" "$hi" || { echo "FAIL: $label took $(perl -e 'printf "%.2f", $ARGV[1] - $ARGV[0]' "$t0" "$t1") s, expected $lo to $hi"; return 1; }
}
MUT_CHECK=corpus_rows
corpus_rows "$R" || die "the corpus rows"
nm -m "$D/ls/libSystem.B.dylib" | grep -E "external _qsort_r$" | grep -qv weak || die "qsort_r in the dylib is not our strong definition"
echo "ok: gwc, genv, gsortcfg, randprobe, gdate, gcalc and scanprobe (sscanf conversions, an expression calculator, time and sleep by relation; flags and bundles, getopt errors, optreset, argv[0] forms, environment edits, sorting with a context and seeded shuffles, rand checkpoints): stdout, stderr and status equal the host's; qsort_r is ours and not weak"

# gate DIR TBD: every symbol a corpus program imports is in the tbd, and every call of the batch (needs.txt) is in the tbd and imported by some program
gate() {
	local dir="$1" exp imp need bad
	exp="$(python3 -I "$LS/tbd_symbols.py" "$2" | LC_ALL=C sort)"
	imp="$(for p in $PROGS; do nm -u "$dir/$p" | awk '{print $NF}'; done | LC_ALL=C sort -u)"
	need="$(grep -v '^#' "$HERE/libc/corpus/needs.txt" | LC_ALL=C sort)"
	bad="$(LC_ALL=C comm -23 <(echo "$imp") <(echo "$exp") | tr '\n' ' ')"; [ -z "$bad" ] || { echo "FAIL: imported but not exported: $bad"; return 1; }
	bad="$(LC_ALL=C comm -23 <(echo "$need") <(echo "$exp") | tr '\n' ' ')"; [ -z "$bad" ] || { echo "FAIL: needs.txt names symbols the tbd lacks: $bad"; return 1; }
	bad="$(LC_ALL=C comm -23 <(echo "$need") <(echo "$imp") | tr '\n' ' ')"; [ -z "$bad" ] || { echo "FAIL: exported for the batch but no corpus program imports: $bad"; return 1; }
}
gate "$R/app" "$LS/libSystem.tbd" || die "the corpus completeness gate"
echo "ok: every import of the corpus programs is in libSystem.tbd, and each of the $(grep -vc '^#' "$HERE/libc/corpus/needs.txt") calls of the batch is imported by one"
# gate mutations: a program copy that imports one more symbol, a tbd copy without one, and copies without any call of srand
GM="$D/gate/$(date +%Y%m%d-%H%M%S)-$$"; mkdir -p "$GM"
gate_mut() { # name expect-text: runs the gate over $GM/name/app and $GM/name/tbd and requires it to fail with the text
	local out; out="$(gate "$GM/$1/app" "$GM/$1/tbd" 2>&1)" && { echo "FAIL: gate mutation '$1' passed"; exit 1; }
	case "$out" in *"$2"*) echo "ok: gate mutation '$1' is caught ($out)" ;; *) echo "FAIL: gate mutation '$1' failed for another reason: $out"; exit 1 ;; esac
}
mkdir -p "$GM/long_option/app"; cp -R "$R/app/." "$GM/long_option/app/"; cp "$LS/libSystem.tbd" "$GM/long_option/tbd"
sed 's/int c, bad = 0, any = 0, files;/int c, bad = 0, any = 0, files; extern int getopt_long(void); getopt_long();/' "$HERE/libc/corpus/gwc.c" > "$GM/long_option/gwc.c"
guest "$GM/long_option/app/gwc" "$GM/long_option/gwc.c" -Wl,-undefined,dynamic_lookup
gate_mut long_option "_getopt_long"
mkdir -p "$GM/no_usleep/app"; cp -R "$R/app/." "$GM/no_usleep/app/"; sed 's/_usleep,//' "$LS/libSystem.tbd" > "$GM/no_usleep/tbd"
gate_mut no_usleep "_usleep"
mkdir -p "$GM/no_srand/app"; cp -R "$R/app/." "$GM/no_srand/app/"; cp "$LS/libSystem.tbd" "$GM/no_srand/tbd"
for p in gsortcfg randprobe; do sed 's/srand(seeds\[s\]);//; s/srand(seed);//' "$HERE/libc/corpus/$p.c" > "$GM/no_srand/$p.c"; guest "$GM/no_srand/app/$p" "$GM/no_srand/$p.c"; done
gate_mut no_srand "_srand"
RUN="$(date +%Y%m%d-%H%M%S)-$$"
mkdir -p "$D/mut/$RUN"
mutate getopt_wording_unix ours libc/patches/0003-getopt-darwin.patch 's/illegal option -- /unrecognized option: /' 'FAIL: gwc unknown option differs'
mutate getopt_optreset_ignored ours libc/patches/0003-getopt-darwin.patch 's/^+\tif (__optreset) {/+\tif (0 \&\& __optreset) {/' 'FAIL: gwc two bad options in one bundle differs'
mutate getopt_dashdash_continues musl src/misc/getopt.c "s/if (argv\[optind\]\[1\] == '-' && !argv\[optind\]\[2\])/if (0)/" 'FAIL: gwc -- ends the options differs'
mutate getopt_colon_ignored musl src/misc/getopt.c "s/if (optstring\[0\] == ':') return ':';//" 'FAIL: gwc missing argument differs'
mutate putc_owner_bad_address ours libc/shim/pthread_impl.h 's/^#define __pthread_self() .*/#define __pthread_self() ((struct pthread *)16)/' 'FAIL: gwc unknown option differs'
mutate getopt_lone_dash_always_ends ours libc/patches/0003-getopt-darwin.patch "s/ \\&\\& !strchr(optstring, '-')//" 'FAIL: getopt: a lone - is the option - when the string lists it differs'
mutate getopt_stale_optarg ours libc/patches/0003-getopt-darwin.patch 's/^+\toptarg = 0;/+\t(void)0;/' 'FAIL: getopt: optarg cleared on a non-argument option differs'
mutate setenv_overwrite_ignored ours libc/patches/0004-env-one-rm-add.patch 's/if (!overwrite && getenv(var)) free(s);/if (0) free(s);/' 'FAIL: genv overwrite 0 and 1 differs'
mutate setenv_einval_dropped musl src/env/setenv.c 's/ || var\[l1\]) {/) {/' 'FAIL: genv EINVAL for an empty name, a name with =, and NULL differs'
mutate unsetenv_null_deref ours libc/patches/0004-env-one-rm-add.patch 's/!name || //' 'FAIL: genv EINVAL for an empty name, a name with =, and NULL differs'
mutate unsetenv_hole musl src/env/unsetenv.c 's/\*eo++ = \*e;/eo++;/' 'FAIL: genv unset of an absent name and of a launch variable differs'
mutate qsort_r_args_swapped ours libc/glue/qsort_r.c 's/return t->cmp(t->ctx, a, b);/return t->cmp((void *)a, b, t->ctx);/' 'FAIL: gsortcfg text order differs'
mutate rand_multiplier ours libc/glue/rand.c 's/\* 16807 %/* 48271 %/' 'FAIL: gsortcfg -s 1 differs'
mutate rand_zero_state ours libc/glue/rand.c 's/state = 123459876;/state = 1;/' 'FAIL: gsortcfg -s 0 differs'
mutate time_in_microseconds ours libc/glue/time.c 's/long s = t.sec;/long s = t.sec * 1000000 + t.usec;/' 'FAIL: gdate --now (ours)'
mutate time_null_deref ours libc/glue/time.c 's/if (out) \*out = s;/*out = s;/' 'FAIL: gdate --now differs'
mutate usleep_read_as_ms ours libc/glue/sleep.c 's/us \/ 1000000, (long)(us % 1000000) \* 1000/us \/ 1000, (long)(us % 1000) * 1000000/' 'FAIL: gdate usleep(250000)'
mutate clocks_per_sec_wrong ours libc/include/time.h 's/((clock_t)1000000)/((clock_t)1000)/' 'FAIL: gdate struct tm, clock_t, time_t and CLOCKS_PER_SEC differs'
mutate tm_gmtoff_zone_swapped ours libc/include/time.h 's/long tm_gmtoff; char \*tm_zone;/char *tm_zone; long tm_gmtoff;/' 'FAIL: gdate struct tm, clock_t, time_t and CLOCKS_PER_SEC differs'
mutate clock_seconds_underscaled ours libc/glue/time.c 's/(u.utime.sec + u.stime.sec) \* 1000000/(u.utime.sec + u.stime.sec) * 1000/' 'printed [clock went backwards]'
mutate clock_seconds_overscaled ours libc/glue/time.c 's/(u.utime.sec + u.stime.sec) \* 1000000/(u.utime.sec + u.stime.sec) * 1000000000/' 'printed [clock jumped]'
mutate clock_returns_zero ours libc/glue/time.c 's/(u.utime.sec + u.stime.sec) \* 1000000 + (unsigned long)(u.utime.usec + u.stime.usec)/0/' 'FAIL: gdate --cpu (ours)'
mutate leap_century_rule_dropped musl src/time/__year_to_secs.c 's/^\t\t\t\*is_leap = 0;$/\t\t\t*is_leap = 1;/' 'FAIL: gdate epoch -2208988800 differs'
mutate yday_off_by_one musl src/time/strftime.c 's/tm->tm_yday+1/tm->tm_yday+2/' 'FAIL: gdate epoch 0 differs'
mutate utc_named_gmt ours libc/glue/tz.c 's/"UTC"/"GMT"/' 'FAIL: gdate epoch 0 differs'
mutate tz_null_zone_uses_tzname ours libc/patches/0006-strftime-z-darwin.patch 's/fmt = tzname\[tm->tm_isdst > 0\];/fmt = "";/' 'FAIL: gdate zeroed tm, tm_gmtoff and explicit tm_zone differs'
mutate strftime_z_uses_gmtoff ours libc/patches/0006-strftime-z-darwin.patch 's/long off = tm->tm_isdst ? -__darwin_altzone : -timezone,/long off = tm->__tm_gmtoff,/' 'FAIL: gdate zeroed tm, tm_gmtoff and explicit tm_zone differs'
mutate strftime_Z_drops_zone_negdst ours libc/patches/0006-strftime-z-darwin.patch 's/if (tm->__tm_zone) fmt = tm->__tm_zone;/if (tm->__tm_zone \&\& tm->tm_isdst >= 0) fmt = tm->__tm_zone;/' 'FAIL: gdate zeroed tm, tm_gmtoff and explicit tm_zone differs'
mutate strftime_counts_the_nul musl src/time/strftime.c 's/if (l==n) l=n-1;/if (l==n) l=n;/' 'FAIL: gdate a buffer one byte short differs'
mutate scan_i_base_detection musl src/stdio/vfscanf.c 's/^\t\t\tbase = 0;$/\t\t\tbase = 10;/' 'FAIL: sscanf over 57 format and input pairs differs'
mutate scan_width_ignored musl src/stdio/vfscanf.c "s/width = 10\*width + \*p - '0';/width = 0;/" 'FAIL: sscanf over 57 format and input pairs differs'
mutate scan_n_not_counted musl src/stdio/vfscanf.c 's/store_int(dest, size, pos);/store_int(dest, size, 0);/' 'FAIL: sscanf over 57 format and input pairs differs'
mutate scan_eof_as_zero musl src/stdio/vfscanf.c 's/if (!matches) matches--;/;/' 'FAIL: sscanf over 57 format and input pairs differs'
UTF8_TP='s/^#define CURRENT_UTF8 1$//; s/^#undef CURRENT_UTF8$//'
mutate utf8_from_thread_pointer ours libc/shim/locale_impl.h "$UTF8_TP" 'FAIL: getopt: a non-ASCII option character'
# the same change built as a release build is stopped by build_libc.sh before it can run; a copy of its own, mutate removes its trees
UM="$D/mut/$RUN/thread_pointer_gate"; mkdir -p "$UM/src"; cp -R "$LS/." "$UM/src/"; sed -i '' -e "$UTF8_TP" "$UM/src/libc/shim/locale_impl.h"
if DARLING_LIBC="$(darling_dir "$MUSL" "$REPO")" "$UM/src/build.sh" "$UM/src" "$UM/gated" > "$UM/gate.log" 2>&1; then die "a libc that reads the thread pointer passed the build gate"; fi
grep -q "libc objects read the thread pointer: .*mbrtowc" "$UM/gate.log" || die "the thread pointer build failed for another reason: $(tail -3 "$UM/gate.log")"
echo "ok: the build gate stops a libc whose objects read the thread pointer"
mutate strftime_I_past_noon musl src/time/strftime.c 's/else if (val > 12) val -= 12;/else if (val > 12) val -= 0;/' 'FAIL: gdate other letters 1700000000 differs'
mutate strftime_p_at_noon musl src/time/strftime.c 's/tm->tm_hour >= 12 ? PM_STR/tm->tm_hour > 12 ? PM_STR/' 'FAIL: gdate other letters 1514808000 differs'
mutate strftime_V_always_1 musl src/time/strftime.c 's/val = week_num(tm);/val = 1;/' 'FAIL: gdate other letters 1700000000 differs'
mutate timegm_no_year_carry musl src/time/__tm_to_secs.c 's/year += adj;/(void)adj;/' 'FAIL: gdate timegm of month 13 differs'
mutate timegm_fields_not_written musl src/time/timegm.c 's/\*tm = new;/(void)new;/' 'FAIL: gdate timegm of month 13 differs'
mutate usleep_drops_seconds ours libc/glue/sleep.c 's/us \/ 1000000, /0, /' 'FAIL: gdate usleep(1200000) took'
mutate getopt_optional_as_required musl src/misc/getopt.c 's/if (optstring\[i+1\] != .:. || optpos) {/if (1) {/' 'FAIL: getopt: an optional argument differs'
mutate scan_2c_as_c musl src/stdio/vfscanf.c 's/if (width < 1) width = 1;/width = 1;/' 'FAIL: sscanf over 57 format and input pairs differs'
mutate scan_bare_size_modifier ours libc/patches/0007-scanf-format-end-and-L.patch 's/if (!t) { matches = -1; goto match_fail; }/;/' 'FAIL: sscanf over 57 format and input pairs differs'
mutate scan_Ld_not_stored ours libc/patches/0007-scanf-format-end-and-L.patch 's/case SIZE_L:/case 99:/' 'FAIL: sscanf over 57 format and input pairs differs'
mutate unsetenv_first_duplicate_only musl src/env/unsetenv.c "s/if (!strncmp(name, \*e, l) \&\& l\[\*e\] == '=')/if (eo == e \&\& !strncmp(name, *e, l) \&\& l[*e] == '=')/" 'FAIL: genv unset of a name that is there twice differs'
mutate setenv_prefix_replaces musl src/env/putenv.c 's/!strncmp(s, \*e, l+1)/!strncmp(s, *e, l)/' 'FAIL: genv set of a prefix of another name differs'
mutate optreset_moves_optind ours libc/patches/0003-getopt-darwin.patch 's/^+\tif (__optreset) {$/+\tif (__optreset \&\& (optind = 1)) {/' 'FAIL: getopt: optreset leaves optind where it is differs'
mutate getopt_colon_accepted musl src/misc/getopt.c "s/if (d != c || c == ':') {/if (d != c) {/" 'FAIL: getopt: -: is not an option differs'
mutate scan_hhd_writes_two musl src/stdio/vfscanf.c 's/\*(char \*)dest = i;/*(short *)dest = i;/' 'FAIL: sscanf over 57 format and input pairs differs'
mutate scan_bad_letter_counted ours libc/patches/0007-scanf-format-end-and-L.patch 's/if (!strchr(.*goto fmt_fail;/;/' 'FAIL: sscanf of an unknown letter after a size modifier'
mutate timegm_keeps_isdst musl src/time/timegm.c 's/\*tm = new;/new.tm_isdst = tm->tm_isdst; *tm = new;/;s/tm->tm_isdst = 0;/;/' 'FAIL: gdate timegm resets isdst and gmtoff differs'
mutate timegm_keeps_gmtoff musl src/time/timegm.c 's/\*tm = new;/new.__tm_gmtoff = tm->__tm_gmtoff; *tm = new;/;s/tm->__tm_gmtoff = 0;/;/' 'FAIL: gdate timegm resets isdst and gmtoff differs'
mutate qsort_wide_truncated musl src/stdlib/qsort.c 's/width -= l;/width = 0;/' 'FAIL: gsortcfg records of 700 bytes differs'
mutate putenv_frees_old_array ours libc/patches/0004-env-one-rm-add.patch 's|^+\t\t/\* no free(oldenv).*$|+\t\tfree(oldenv);|' 'FAIL: genv environ put back after a setenv elsewhere differs'
mutate lctrans_null ours libc/glue/glue.c 's/__lctrans_cur(const char \*msg) { return msg; }/__lctrans_cur(const char *msg) { return 0; }/' 'FAIL: gwc unknown option differs'
echo "corpus PASS"
