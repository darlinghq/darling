#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Loopback host leg: frames through the dh_vdec loopback equal the V2 references (callback order from vref_nv12's hand-driven VT
# run, sorted by pts from AVAssetReader, which shares no code with the engine), on every clip and format, roomy and tight; the rules
# suite plain, under ASan and UBSan, and (native arch) under TSan. Usage: host.sh [ARCH...] (default: this host's).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
. "$HERE/../../../../../src/startup/mldr/macos/host/host_arch.sh"
ARCHES=("$@")
[ ${#ARCHES[@]} -gt 0 ] || ARCHES=("$HOST_ARCH")
CLIPS="a b c d e e_pc pal f"
fail() { echo "loopback host: $*" >&2; exit 1; }
T=$(mktemp -d "${TMPDIR:-/tmp}/lbhost.XXXXXX")
trap 'rm -rf "$T"' EXIT
"$HERE/../v2/clips.sh" "$T/clips"
FW=(-framework AVFoundation -framework CoreMedia -framework CoreVideo -framework VideoToolbox -framework Foundation)
for ARCH in "${ARCHES[@]}"; do
	run() { if [ "$ARCH" = "$HOST_ARCH" ]; then "$@"; else arch -"$ARCH" "$@"; fi; }
	B=$T/$ARCH
	mkdir -p "$B"
	clang -arch "$ARCH" -fobjc-arc -O2 -Wno-deprecated-declarations -I"$HERE/../v2" "$HERE/../v2/vref_nv12.m" -o "$B/vref" "${FW[@]}"
	"$HERE/build.sh" "$ARCH" plain "$B/t"
	"$HERE/build.sh" "$ARCH" asan "$B/t_asan"
	bad=0
	for c in $CLIPS; do
		for fmt in 420v 420f BGRA; do
			clip=$T/clips/$c.mov
			run "$B/vref" vt "$fmt" "$clip" >"$B/vt"
			run "$B/vref" reader "$fmt" "$clip" | cut -d' ' -f2- >"$B/ref"
			for mode in roomy tight; do
				args=(equiv "$fmt" "$clip")
				[ "$mode" = tight ] && args+=(tight)
				run "$B/t" "${args[@]}" >"$B/lb" || { echo "FAIL $ARCH $fmt $c $mode: test failed"; bad=1; continue; }
				cmp -s "$B/vt" "$B/lb" || { echo "FAIL $ARCH $fmt $c $mode: loopback != VT callback order"; bad=1; }
				# order by pts through the reader's own order: the reader prints sorted, so sort the loopback lines the same way
				awk '{ split($2, r, "/"); printf "%.9f %s\n", r[1] / r[2], $0 }' "$B/lb" | sort -n -k1,1 | cut -d' ' -f3- >"$B/lbs"
				cmp -s "$B/ref" "$B/lbs" || { echo "FAIL $ARCH $fmt $c $mode: loopback != AVAssetReader"; bad=1; }
			done
		done
	done
	for suite in rules faults threads; do
		run "$B/t" $suite "$T/clips/a.mov" >/dev/null || { echo "FAIL $ARCH $suite"; bad=1; }
		run "$B/t_asan" $suite "$T/clips/a.mov" >/dev/null 2>"$B/asan.log" || { cat "$B/asan.log"; echo "FAIL $ARCH $suite under ASan"; bad=1; }
	done
	if [ "$ARCH" = "$HOST_ARCH" ]; then
		"$HERE/build.sh" "$ARCH" tsan "$B/t_tsan"
		for suite in rules faults threads; do
			"$B/t_tsan" $suite "$T/clips/a.mov" >/dev/null 2>"$B/tsan.log" || { cat "$B/tsan.log"; echo "FAIL $suite under TSan"; bad=1; }
		done
	fi
	[ $bad = 0 ] || fail "$ARCH: mismatches"
	echo "loopback host $ARCH OK"
done
