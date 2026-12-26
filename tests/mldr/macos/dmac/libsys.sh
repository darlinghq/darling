#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# dmac with guests linked to our private libSystem: each guest runs (a) straight through its engine with --libsystem or
# --root, (b) through `dmac run` with the same option, and (c) as the host build of the same source where one exists.
# Status and stdout must agree across a, b and c (hello has no host build: its stdout must equal the harness literal),
# and the engine banner (arm64: all of stderr) across a and b. Inputs are the outputs the arch harnesses leave behind;
# a missing one SKIPs loudly, REQUIRE=arm64,x86_64,i386,ppc turns a skip into FAIL.
# Env: ENGINES (also the default home of the inputs), OUT, DMAC, REQUIRE, X86 I386 PPC (x86guest/i386guest/ppcguest OUT),
# ARM64_LIBC (dyld-port libc.sh OUT/libc).
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
ENG="${ENGINES:-$REPO/build-macos}"
OUT="${OUT:-$REPO/build-macos/dmac}/libsys"
X86="${X86:-$ENG/x86guest}"; I386="${I386:-$ENG/i386guest}"; PPCG="${PPC:-$ENG/ppcguest}"
ALIBC="${ARM64_LIBC:-$ENG/dyld/out/libc}"
DMAC="${DMAC:-$(env -u OUT "$REPO/src/startup/mldr/macos/dmac/build.sh" | tail -1)}"
[ -x "$DMAC" ] && DMAC="$(cd "$(dirname "$DMAC")" && pwd -P)/$(basename "$DMAC")" || { echo "FAIL: no dmac at $DMAC"; exit 2; }
LAUNCH="$ENG/dyld/out/test/launch"; DYLD="$ENG/dyld/out/test/dyld"; FEX="$ENG/fex/fex_host"; PPC="$ENG/ppc/build/ppcg_host"
mkdir -p "$OUT" && OUT="$(cd "$OUT" && pwd -P)" || { echo "FAIL: cannot create $OUT"; exit 2; }
bad=0; skipped=()
skip() { echo "SKIP $1: $2"; skipped+=("$1"); }
lim() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }
banner() { grep -E '^(fex_host|ppcg_host): host arch=' "$1" | head -1; }
fresh() { rm -rf "$1"; mkdir -p "$1"; (cd "$1" && pwd -P); }

# one run: TAG CWD then the command; @S@ in the command becomes a fresh scratch dir for this run only
ENVV=()
go() {
	local tag="$1" cwd="$2"; shift 2
	local a=() x s; s="$(fresh "$OUT/$tag.s")"
	for x in "$@"; do [ "$x" = @S@ ] && a+=("$s") || a+=("$x"); done
	[ -d "$cwd" ] || { echo "FAIL: $tag: no directory $cwd"; exit 2; }
	(cd "$cwd" && umask 022 && lim env -i "${ENVV[@]}" "${a[@]}" < /dev/null > "$OUT/$tag.out" 2> "$OUT/$tag.err"); echo $? > "$OUT/$tag.rc"
}
# row ARCH NAME STATUS MUST OPT VALUE CWD REF|=STDOUT GUEST [ARG...] -- DIRECT_ENGINE_PREFIX...
# every run must exit STATUS and print no FAIL line; MUST (or -) is an ERE stdout must match, so a failure all
# three runs share (a broken fixture, a failing host build) cannot pass as agreement
row() {
	local arch="$1" name="$2" want="$3" must="$4" opt="$5" val="$6" cwd="$7" ref="$8" guest="$9"; shift 9
	local args=(); while [ "$1" != -- ]; do args+=("$1"); shift; done; shift
	local t="$OUT/$arch.$name" why=""
	if [ "$arch" = arm64 ]; then go "$arch.$name.a" "$cwd" "$@" "$guest" ${args[@]+"${args[@]}"}
	else go "$arch.$name.a" "$cwd" "$@" "$opt" "$val" "$guest" ${args[@]+"${args[@]}"}; fi
	go "$arch.$name.b" "$cwd" "$DMAC" run --engines "$ENG" "$opt" "$val" "$guest" ${args[@]+"${args[@]}"}
	case "$ref" in
		=*) echo "$want" > "$t.c.rc"; printf '%s\n' "${ref#=}" > "$t.c.out" ;;
		*) go "$arch.$name.c" "$cwd" "$ref" ${args[@]+"${args[@]}"} ;;
	esac
	[ "$(cat "$t.a.rc")" = "$want" ] && cmp -s "$t.a.rc" "$t.b.rc" && cmp -s "$t.a.rc" "$t.c.rc" || why="want status $want: direct $(cat "$t.a.rc") dmac $(cat "$t.b.rc") ref $(cat "$t.c.rc")"
	[ -n "$why" ] || { cmp -s "$t.a.out" "$t.c.out" && cmp -s "$t.b.out" "$t.c.out"; } || why="stdout differs: $(diff "$t.c.out" "$t.b.out" | head -4 | tr '\n' ' ')"
	[ -n "$why" ] || [ -s "$t.c.out" ] || why="the reference printed nothing"
	[ -n "$why" ] || ! grep -q FAIL "$t.c.out" || why="the program reports failure: $(grep FAIL "$t.c.out" | head -2 | tr '\n' ' ')"
	[ -n "$why" ] || [ "$must" = - ] || grep -Eq "$must" "$t.b.out" || why="stdout lacks /$must/"
	if [ -z "$why" ] && [ "$arch" = arm64 ]; then
		cmp -s "$t.a.err" "$t.b.err" && cmp -s "$t.a.err" "$t.c.err" || why="stderr differs: $(diff "$t.c.err" "$t.b.err" | head -4 | tr '\n' ' ')"
	elif [ -z "$why" ]; then
		[ -n "$(banner "$t.a.err")" ] && [ "$(banner "$t.a.err")" = "$(banner "$t.b.err")" ] || why="banner '$(banner "$t.a.err")' vs '$(banner "$t.b.err")'"
	fi
	if [ -z "$why" ]; then echo "ok: $arch $name (direct, dmac and reference: status $(cat "$t.a.rc"), $(wc -l < "$t.c.out" | tr -d ' ') stdout lines)"
	else echo "FAIL: $arch $name: $why"; tail -2 "$t.b.err"; bad=1; fi
}

# the stat fixture the arch harnesses give bsd: 4 GiB + 10 sparse, mode 0640, fixed times, a user flag, our gid
FX="$OUT/fx.txt"
printf 'fixture 10' > "$FX"; truncate -s 4294967306 "$FX"; chmod 0640 "$FX"; touch -t 200101020304.05 "$FX"; touch -m -t 200202030405.06 "$FX"
touch -a -t 200303040506.07 "$FX"; chflags hidden "$FX"; chgrp "$(id -g)" "$FX"
BIG=(); [ "$(stat -f %i /usr/bin/true)" -gt 4294967295 ] && BIG=(/usr/bin/true)
# argv[0] differs between the engine runs and the host build; the fex and ppc guests never read it
grep -q 'argv\[0\]' "$REPO/tests/mldr/macos/libsystem_bsd.c" "$REPO/tests/mldr/macos/libsystem_hello.c" "$REPO/tests/mldr/macos/ppcguest/hello.c" &&
	{ echo "FAIL: a guest reads argv[0]; the host reference cannot match it"; bad=1; }

ENVV=(PATH=/usr/bin:/bin LC_ALL=C)
fexrows() { # ARCH DIR
	local arch="$1" d="$2" L="$2/lib/libSystem.B.dylib"
	row "$arch" hello 0 - --libsystem "$L" "$OUT" "=hello from the guest" "$d/g/hello" 0 -- "$FEX" --mode "$arch"
	row "$arch" exit7 7 - --libsystem "$L" "$OUT" "=hello from the guest" "$d/g/hello" 0 7 -- "$FEX" --mode "$arch"
	row "$arch" bsd 0 '^fx atime = 1046' --libsystem "$L" "$OUT" "$d/g/bsd_ref" "$d/g/bsd" @S@ "$FX" /dev/null ${BIG[@]+"${BIG[@]}"} -- "$FEX" --mode "$arch"
}
fexarch() { # ARCH DIR HARNESS
	if [ ! -x "$FEX" ]; then skip "$1" "BUILD_ONLY=1 src/startup/mldr/emu/fex/macos/run.sh"
	elif [ ! -f "$2/g/bsd" ] || [ ! -f "$2/lib/libSystem.B.dylib" ]; then skip "$1" "tests/mldr/macos/$3/run.sh (OUT=$2)"
	else fexrows "$1" "$2"; fi
}
fexarch x86_64 "$X86" x86guest
fexarch i386 "$I386" i386guest

if [ ! -x "$PPC" ]; then skip ppc "PPC_EXTRA_TARGETS=ppcg_host BUILD_ONLY=1 src/startup/mldr/emu/ppc/macos/run.sh"
elif [ ! -f "$PPCG/g/bsd" ] || [ ! -f "$PPCG/lib/libSystem.B.dylib" ]; then skip ppc "tests/mldr/macos/ppcguest/run.sh (OUT=$PPCG)"
else
	L="$PPCG/lib/libSystem.B.dylib"
	row ppc hello 0 - --libsystem "$L" "$OUT" "=hello from the ppc guest" "$PPCG/g/hello" 0 -- "$PPC"
	row ppc exit7 7 - --libsystem "$L" "$OUT" "=hello from the ppc guest" "$PPCG/g/hello" 7 -- "$PPC"
	row ppc bsd 0 '^fx atime = 1046' --libsystem "$L" "$OUT" "$PPCG/g/bsd_ref" "$PPCG/g/bsd" @S@ "$FX" /dev/null -- "$PPC"
fi

# arm64: libc.sh's programs in its root, the environment and work dir libc.sh uses (libc_misc exits 9 when argc > 2).
# malloc_stress is left out (its host build reports FAIL lines), tty_probe needs a pty, strerr_probe our own table.
if [ ! -x "$LAUNCH" ] || [ ! -f "$DYLD" ]; then skip arm64 "src/startup/mldr/macos/dyld-port/run.sh"
elif [ ! -f "$ALIBC/root/app/libc_misc" ] || [ ! -f "$ALIBC/ref/libc_misc" ]; then skip arm64 "src/startup/mldr/macos/dyld-port/libc.sh"
else
	R="$(cd "$ALIBC/root" && pwd -P)"; W="$ALIBC/work"; A="$R/app"; F="$ALIBC/ref"
	ENVV=(LIBC_T=abc LIBC_E=)
	row arm64 libc_misc 0 "^argc 2, _NSGetArgc 2, argv same 1, progname ok 1$" --root "$R" "$W" "$F/libc_misc" "$A/libc_misc" "$W" -- "$LAUNCH" --root "$R" "$DYLD"
	row arm64 libc_misc_exit9 9 "^arg 3 \\[second\\]$" --root "$R" "$W" "$F/libc_misc" "$A/libc_misc" "$W" first second -- "$LAUNCH" --root "$R" "$DYLD"
	row arm64 wcsort 0 - --root "$R" "$W" "$F/wcsort" "$A/wcsort" mixed.txt -- "$LAUNCH" --root "$R" "$DYLD"
	row arm64 printf_conf 0 - --root "$R" "$W" "$F/printf_conf" "$A/printf_conf" -- "$LAUNCH" --root "$R" "$DYLD"
fi

if [ "${#skipped[@]}" -gt 0 ]; then echo "SKIPPED: ${skipped[*]}"; else echo "SKIPPED: none"; fi
for a in ${skipped[@]+"${skipped[@]}"}; do case ",${REQUIRE:-}," in *",$a,"*) echo "FAIL: $a is required but its inputs are not built"; bad=1;; esac; done
exit $bad
