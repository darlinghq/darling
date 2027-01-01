#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# dmac with guests linked to our private libSystem, as cases of diff.sh: each guest runs through `dmac run` with
# --libsystem or --root, straight through its engine, and as the host build of the same source where one exists
# (hello has none: its stdout must be the harness text). Status, stdout and the files each run leaves in its work dir
# must agree, plus the engine banner (arm64: all of stderr). Inputs are the outputs the arch harnesses leave behind;
# a missing one SKIPs loudly, REQUIRE (a comma list of arches) turns a skip into FAIL. inputs.sh builds them all.
# Env: ENGINES (also the default home of the inputs), OUT, DMAC, REQUIRE, X86 I386 PPC (x86guest/i386guest/ppcguest OUT),
# LIBC_X86_64 LIBC_I386 LIBC_PPC (*_libc.sh OUT), ARM64_LIBC (dyld-port libc.sh OUT/libc).
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
ENGINES="${ENGINES:-$REPO/build-macos}"
D_OUT="${OUT:-$REPO/build-macos/dmac}/libsys"
X86="${X86:-$ENGINES/x86guest}"; I386="${I386:-$ENGINES/i386guest}"; PPCG="${PPC:-$ENGINES/ppcguest}"
ALIBC="${ARM64_LIBC:-$ENGINES/dyld/out/libc}"
DMAC="${DMAC:-$(env -u OUT "$REPO/src/startup/mldr/macos/dmac/build.sh" | tail -1)}"
[ -x "$DMAC" ] && DMAC="$(cd "$(dirname "$DMAC")" && pwd -P)/$(basename "$DMAC")" || { echo "FAIL: no dmac at $DMAC"; exit 2; }
LAUNCH="$ENGINES/dyld/out/test/launch"; DYLD="$ENGINES/dyld/out/test/dyld"; FEX="$ENGINES/fex/fex_host"; PPC="$ENGINES/ppc/build/ppcg_host"
mkdir -p "$D_OUT" && D_OUT="$(cd "$D_OUT" && pwd -P)" || { echo "FAIL: cannot create $D_OUT"; exit 2; }
. "$HERE/diff.sh"
. "$HERE/host_engines.sh"
bad=0

# the stat fixture the arch harnesses give bsd: 4 GiB + 10 sparse, mode 0640, fixed times, a user flag, our gid
FX="$D_OUT/fx.txt"
printf 'fixture 10' > "$FX"; truncate -s 4294967306 "$FX"; chmod 0640 "$FX"; touch -t 200101020304.05 "$FX"; touch -m -t 200202030405.06 "$FX"
touch -a -t 200303040506.07 "$FX"; chflags hidden "$FX"; chgrp "$(id -g)" "$FX"
BIG=(); [ "$(stat -f %i /usr/bin/true)" -gt 4294967295 ] && BIG=(/usr/bin/true)
# argv[0] differs between the engine runs and the host build; the fex and ppc guests never read it
grep -q 'argv\[0\]' "$REPO/tests/mldr/macos/libsystem_bsd.c" "$REPO/tests/mldr/macos/libsystem_hello.c" "$REPO/tests/mldr/macos/ppcguest/hello.c" &&
	{ echo "FAIL: a guest reads argv[0]; the host reference cannot match it"; bad=1; }

# hello: x86_64/i386 take the status from argv[2], ppc from argv[1]; bsd: scratch dir, fixture, /dev/null[, big inode]
guestrows() { # ARCH DIR TEXT ENGINE_PREFIX...
	local arch="$1" d="$2" text="$3"; shift 3
	local L="$d/lib/libSystem.B.dylib" s0=(0) s7=(0 7); [ "$arch" = ppc ] && { s0=(0); s7=(7); }
	D_STATUS=0; dliteral "$text"; D_OPTS=(--libsystem "$L"); D_DIRECT=("$@" --libsystem "$L"); dcase "$arch.hello" "$d/g/hello" "${s0[@]}"
	D_STATUS=7; dliteral "$text"; D_OPTS=(--libsystem "$L"); D_DIRECT=("$@" --libsystem "$L"); dcase "$arch.exit7" "$d/g/hello" "${s7[@]}"
	local big=(); [ "$arch" = ppc ] || big=(${BIG[@]+"${BIG[@]}"})
	D_STATUS=0; D_REF="$d/g/bsd_ref"; D_MUST='^fx atime = 1046'; D_OPTS=(--libsystem "$L"); D_DIRECT=("$@" --libsystem "$L")
	dcase "$arch.bsd" "$d/g/bsd" @W@ "$FX" /dev/null ${big[@]+"${big[@]}"}
}
fexarch() { # ARCH DIR HARNESS
	local why; if why="$(no_engine "$1")"; then dskip "$1" "$why"
	elif [ "$1" = "$HOST_ARCH" ]; then dskip "$1" "no $1 guest dyld is built yet"
	elif [ ! -x "$FEX" ]; then dskip "$1" "BUILD_ONLY=1 src/startup/mldr/emu/fex/macos/run.sh"
	elif [ ! -f "$2/g/bsd" ] || [ ! -f "$2/lib/libSystem.B.dylib" ]; then dskip "$1" "tests/mldr/macos/$3/run.sh (OUT=$2)"
	else guestrows "$1" "$2" "hello from the guest" "$FEX" --mode "$1"; fi
}
fexarch x86_64 "$X86" x86guest
fexarch i386 "$I386" i386guest
if [ ! -x "$PPC" ]; then dskip ppc "PPC_EXTRA_TARGETS=ppcg_host BUILD_ONLY=1 src/startup/mldr/emu/ppc/macos/run.sh"
elif [ ! -f "$PPCG/g/bsd" ] || [ ! -f "$PPCG/lib/libSystem.B.dylib" ]; then dskip ppc "tests/mldr/macos/ppcguest/run.sh (OUT=$PPCG)"
else guestrows ppc "$PPCG" "hello from the ppc guest" "$PPC"; fi

# libc_test (malloc, stdio, qsort, strtod, setjmp, stat, dirent, iovec, atexit): the musl-based libSystem, one source
# per arch. The fixture holds the symlink the program reads; each script passes its own environment probe. The x86_64
# and i386 programs leave a sparse file just over 4 GiB, which difftree.py digests by its data blocks alone (SEEK_DATA), not in full.
libcrow() { # ARCH OUT PROG_DIR ENV_NAME=VALUE STDIN ARGS(comma list) ENGINE_PREFIX...
	local arch="$1" d="$2" g="$3" ev="$4" in="$5" args="$6" why; shift 6
	if why="$(no_engine "$arch")"; then dskip "$arch" "$why"; return
	elif [ "$arch" = "$HOST_ARCH" ]; then dskip "$arch" "no $arch guest dyld is built yet"; return
	elif [ ! -x "$1" ]; then dskip "$arch" "no engine $1 (tests/mldr/macos/dmac/inputs.sh $arch)"; return
	elif [ ! -f "$g/libc_test" ] || [ ! -f "$g/libc_test_ref" ] || [ ! -f "$d/lib/libSystem.B.dylib" ]; then
		dskip "$arch" "tests/mldr/macos/${arch}_libc.sh (OUT=$d)"; return
	fi
	local a; IFS=, read -r -a a <<< "$args"
	D_STATUS=0; D_REF="$g/libc_test_ref"; D_FIXTURE="$LFX"; D_STDIN="$in"; D_ENV=(PATH=/usr/bin:/bin LC_ALL=C TZ=UTC "$ev")
	[ "$arch" != ppc ] || D_ENV+=(DARWIN_PPC_INTERPRETED_HITS=0)
	D_OPTS=(--libsystem "$d/lib/libSystem.B.dylib"); D_DIRECT=("$@" --libsystem "$d/lib/libSystem.B.dylib")
	dcase "$arch.libc" "$g/libc_test" "${a[@]}"
}
LFX="$D_OUT/libc-fixture"; rm -rf "$LFX"; mkdir -p "$LFX"; ln -s target_name.txt "$LFX/link"
printf 'tok42 99 12.5\n' > "$D_OUT/libc-stdin.txt" # x86_64_libc.sh's stdin
LX="${LIBC_X86_64:-$ENGINES/tests/x86_64_libc}"; LI="${LIBC_I386:-$ENGINES/tests/i386_libc}"; LP="${LIBC_PPC:-$ENGINES/ppc_libc}"
libcrow x86_64 "$LX" "$LX/g" X64_LIBC_TEST=hello_env "$D_OUT/libc-stdin.txt" @W@,@W@/link "$FEX" --mode x86_64
libcrow i386 "$LI" "$LI" I386_LIBC_TEST=hello_env /dev/null @W@,@W@/link "$FEX" --mode i386
libcrow ppc "$LP" "$LP/g" PPC_LIBC_ENV_PROBE=darwin-ppc-ok /dev/null main,@W@,@W@/link "$PPC"

# arm64: libc.sh's programs in its root, with libc.sh's environment and a copy of its work dir as cwd (libc_misc exits
# 9 when argc > 2). malloc_stress is left out (libc.sh's own row covers it), tty_probe needs a pty, strerr_probe
# checks our own table.
if why="$(no_engine arm64)"; then dskip arm64 "$why"
elif [ ! -x "$LAUNCH" ] || [ ! -f "$DYLD" ]; then dskip arm64 "src/startup/mldr/macos/dyld-port/run.sh"
elif [ ! -f "$ALIBC/root/app/libc_misc" ] || [ ! -f "$ALIBC/ref/libc_misc" ]; then dskip arm64 "src/startup/mldr/macos/dyld-port/libc.sh"
else
	R="$(cd "$ALIBC/root" && pwd -P)"; A="$R/app"; F="$ALIBC/ref"
	arm() { # NAME STATUS MUST PROG [ARG...]
		local name="$1" st="$2" must="$3" prog="$4"; shift 4
		D_STATUS="$st"; D_MUST="$must"; D_REF="$F/$prog"; D_STDERR=all; D_FIXTURE="$ALIBC/work"; D_ENV=(LIBC_T=abc LIBC_E=)
		D_OPTS=(--root "$R"); D_DIRECT=("$LAUNCH" --root "$R" "$DYLD"); dcase "arm64.$name" "$A/$prog" "$@"
	}
	arm libc_misc 0 '^argc 2, _NSGetArgc 2, argv same 1, progname ok 1$' libc_misc @W@
	arm libc_misc_exit9 9 '^arg 3 \[second\]$' libc_misc @W@ first second
	arm wcsort 0 '' wcsort mixed.txt
	arm printf_conf 0 '' printf_conf
fi

dsummary || bad=1
exit $bad
