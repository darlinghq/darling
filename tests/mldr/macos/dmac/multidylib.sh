#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# dmac's --dylib and --vchroot with real guests, as cases of diff.sh: each guest runs through `dmac run` and straight
# through its engine with the same options, next to the arm64 build of the same source or the text its harness expects.
# Inputs are the outputs of tests/mldr/macos/{x86_64,i386,ppc}_multidylib.sh (their guests and dylibs, not their
# engines) and mach_m6.sh (its root and its checked stdout). A missing one SKIPs loudly, REQUIRE (a comma list of
# arches) turns a skip into FAIL.
# Env: ENGINES (also the default home of the inputs), OUT, DMAC, REQUIRE, X86_MULTI I386_MULTI PPC_MULTI (the OUT of
# each *_multidylib.sh), M6 (mach_m6.sh OUT/mach_m6).
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
ENGINES="${ENGINES:-$REPO/build-macos}"
D_OUT="${OUT:-$REPO/build-macos/dmac}/multidylib"
X86_MULTI="${X86_MULTI:-$ENGINES/x86_64_multidylib}"; I386_MULTI="${I386_MULTI:-$ENGINES/i386_multidylib}"
PPC_MULTI="${PPC_MULTI:-$ENGINES/ppc_multidylib}"; M6="${M6:-$ENGINES/tests/mach_m6}"
DMAC="${DMAC:-$(env -u OUT "$REPO/src/startup/mldr/macos/dmac/build.sh" | tail -1)}"
[ -x "$DMAC" ] && DMAC="$(cd "$(dirname "$DMAC")" && pwd -P)/$(basename "$DMAC")" || { echo "FAIL: no dmac at $DMAC"; exit 2; }
LAUNCH="$ENGINES/dyld/out/test/launch"; DYLD="$ENGINES/dyld/out/test/dyld"; FEX="$ENGINES/fex/fex_host"; PPC="$ENGINES/ppc/build/ppcg_host"
mkdir -p "$D_OUT" && D_OUT="$(cd "$D_OUT" && pwd -P)" || { echo "FAIL: cannot create $D_OUT"; exit 2; }
. "$HERE/diff.sh"
. "$HERE/host_engines.sh"
bad=0

# opts DIR DYLIB_NAME...: libSystem and the named dylibs of DIR/lib, for dmac and for the engine in E
opts() {
	local d="$1" l; shift
	D_OPTS=(--libsystem "$d/lib/libSystem.B.dylib")
	for l in "$@"; do D_OPTS+=(--dylib "/usr/lib/$l.dylib=$d/lib/$l.dylib"); done
	D_DIRECT=("${E[@]}" "${D_OPTS[@]}"); D_STATUS=0
}
# ready ARCH ENGINE ENGINE_BUILD DIR LAST: LAST is the file of DIR/g its harness builds last; false, with a SKIP line, when the arch cannot run here
ready() {
	local why
	if why="$(no_engine "$1")"; then dskip "$1" "$why"
	elif [ "$1" = "$HOST_ARCH" ]; then dskip "$1" "--dylib is for emulated guests, $1 is native here"
	elif [ ! -x "$2" ]; then dskip "$1" "$3"
	elif [ ! -f "$4/g/$5" ] || [ ! -f "$4/lib/libSystem.B.dylib" ]; then dskip "$1" "tests/mldr/macos/$1_multidylib.sh (OUT=$4)"
	else return 0; fi
	return 1
}
if ready x86_64 "$FEX" "BUILD_ONLY=1 src/startup/mldr/emu/fex/macos/run.sh" "$X86_MULTI" multidylib_ref; then
	E=("$FEX" --mode x86_64); d="$X86_MULTI"
	opts "$d" libdmath64 libdextra64; D_REF="$d/g/multidylib_ref"; D_MUST='^order=1,2,3$'; dcase x86_64.two "$d/g/multidylib_main" @W@
	opts "$d" libdmath64 libdextra64 libdthird64; dliteral "three=1,2,4:375:44"; dcase x86_64.three "$d/g/three64"
	opts "$d" libdhuge64 libdmath64; dliteral "huge64=6401,126"; dcase x86_64.huge "$d/g/huge64"
fi
# both 32-bit harnesses build the same three programs
multi32() { # ARCH DIR THREE_TEXT HUGE_TEXT
	local d="$2" ref; ref="$(lipo -archs "$d/g/multidylib_test_ref" 2>&1)"
	if [ "$ref" != "$HOST_ARCH" ]; then dskip "$1" "rows two and libsystem-as-dylib: reference build is for '$ref', this host is $HOST_ARCH"
	else
		opts "$d" libdmath; D_REF="$d/g/multidylib_test_ref"; dcase "$1.two" "$d/g/multidylib_test"
		D_OPTS=(--dylib "/usr/lib/libSystem.B.dylib=$d/lib/libSystem.B.dylib" --dylib "/usr/lib/libdmath.dylib=$d/lib/libdmath.dylib")
		D_DIRECT=("${E[@]}" "${D_OPTS[@]}"); D_STATUS=0; D_REF="$d/g/multidylib_test_ref"; dcase "$1.libsystem-as-dylib" "$d/g/multidylib_test"
	fi
	opts "$d" libdmath libdtag; dliteral "$3"; dcase "$1.three" "$d/g/three_test"
	opts "$d" libdhuge libdtag; dliteral "$4"; dcase "$1.huge" "$d/g/huge_test"
}
if ready i386 "$FEX" "BUILD_ONLY=1 src/startup/mldr/emu/fex/macos/run.sh" "$I386_MULTI" multidylib_test_ref; then
	E=("$FEX" --mode i386); multi32 i386 "$I386_MULTI" "three=20260790,20260790,1,0" "huge=16000020,20260790"
fi
if ready ppc "$PPC" "PPC_EXTRA_TARGETS=ppcg_host BUILD_ONLY=1 src/startup/mldr/emu/ppc/macos/run.sh" "$PPC_MULTI" multidylib_test_ref; then
	E=("$PPC"); multi32 ppc "$PPC_MULTI" "three=20260760,0" "huge=16000020,20260760"
fi

# arm64 --vchroot: mach_m6.sh's guest in a copy of its root (it creates and removes files there); t_on.out is
# what mach_m6.sh got from it through its own launcher, and a guest with a failed check exits 1.
if why="$(no_engine arm64)"; then dskip arm64 "$why"
elif [ ! -x "$LAUNCH" ] || [ ! -f "$DYLD" ]; then dskip arm64 "src/startup/mldr/macos/dyld-port/run.sh"
elif [ ! -f "$M6/root/app/m6_guest" ] || [ ! -f "$M6/t_on.out" ]; then dskip arm64 "tests/mldr/macos/mach_m6.sh (its OUT/mach_m6 is $M6)"
elif ! cmp -s "$M6/ls/libSystem.B.dylib" "$M6/root/usr/lib/libSystem.B.dylib"; then dskip arm64 "rerun tests/mldr/macos/mach_m6.sh: an aborted run left another libSystem in $M6/root"
else
	D_STATUS=0; D_FIXTURE="$M6/root"; D_STDERR=all; dliteral "$(cat "$M6/t_on.out")"; D_MUST='^open_sentinel=1$'
	D_OPTS=(--root @W@ --vchroot); D_DIRECT=("$LAUNCH" --root @W@ --vchroot "$DYLD"); dcase arm64.vchroot @W@/app/m6_guest vchroot
fi

dsummary || bad=1
exit $bad
