#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# V2 host leg: generates clips a-f (and e_pc, pal) twice and checks they are byte-identical; per architecture builds the host
# reference vref_nv12 and checks it (reader == hand-driven VT sorted by pts, VT callback order stable, sample sizes and keyframes
# == ffprobe's packets).
# It also runs the avcC unit test (ASan, UBSan).
# It also checks that the in-process decode driver equals the reference.
# The engine test runs the clips through the decode engine (equal to the VT callback order).
# Clips spliced through FORMAT records (a+b, a+c, a+e+pal, e_pc+pal+a) must equal each clip's own reference per segment.
# It also runs the engine's self tests (credit, stall, barrier order, releases, slot bounds, close) plain, under ASan, and under
# TSan and `leaks` on the native arch.
# It also runs the control-path test (ctl.sh) and the test of the control path behind the real channel core (core.sh) and the rings test (rings.sh).
# It also runs the end-to-end test (e2e.sh): a guest over the real rings, engine and VideoToolbox, frames compared with vref.
# Usage: host.sh [ARCH...] (default: this host's); a foreign arch runs under `arch` (Rosetta 2 for x86_64).
# VDEC_SRC and VREF_SRC point the build at scratch copies for the mutation probes.
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
VDEC_SRC=${VDEC_SRC:-$HERE/../../../../../src/desktop-integration/darlinghost/provider/vdec}
VREF_SRC=${VREF_SRC:-$HERE/vref_nv12.m}
. "$HERE/../../../../../src/startup/mldr/macos/host/host_arch.sh"
ARCHES=("$@")
[ ${#ARCHES[@]} -gt 0 ] || ARCHES=("$HOST_ARCH")
CLIPS="a b c d e e_pc pal f"
CLIPS="$CLIPS k10"
FFPROBE=${FFPROBE:-$(command -v ffprobe || true)}

fail() { echo "v2 host: $*" >&2; exit 1; }
[ -n "$FFPROBE" ] || fail "ffprobe not found (set FFPROBE)"
[ -f "$VDEC_SRC/vdec_avcc.c" ] || fail "no vdec_avcc.c in $VDEC_SRC"
[ -f "$VDEC_SRC/vdec_fmt.m" ] || fail "no vdec_fmt.m in $VDEC_SRC"

T=$(mktemp -d "${TMPDIR:-/tmp}/v2host.XXXXXX")
trap 'rm -rf "$T"' EXIT
"$HERE/clips.sh" "$T/clips"
"$HERE/clips.sh" "$T/clips2"
for c in $CLIPS; do cmp -s "$T/clips/$c.mov" "$T/clips2/$c.mov" || fail "clip $c differs between two runs"; done

FW=(-framework AVFoundation -framework CoreMedia -framework CoreVideo -framework VideoToolbox -framework Foundation)
OBJC=(-fobjc-arc -O2 -Wall -Wextra -Werror -Wno-deprecated-declarations)
run() { if [ "$ARCH" = "$HOST_ARCH" ]; then "$@"; else arch -"$ARCH" "$@"; fi; }

for ARCH in "${ARCHES[@]}"; do
	B=$T/$ARCH
	mkdir -p "$B"
	clang -arch "$ARCH" -g -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
	    -I"$VDEC_SRC" "$HERE/avcc_test.c" "$VDEC_SRC/vdec_avcc.c" -o "$B/avcc_test"
	run "$B/avcc_test" || fail "$ARCH: avcc_test failed"
	clang -arch "$ARCH" "${OBJC[@]}" -I"$HERE" "$VREF_SRC" -o "$B/vref" "${FW[@]}"
	clang -arch "$ARCH" "${OBJC[@]}" -I"$HERE" -I"$VDEC_SRC" "$HERE/vdec_driver.m" "$VDEC_SRC/vdec_avcc.c" \
	    "$VDEC_SRC/vdec_fmt.m" -o "$B/driver" "${FW[@]}"
	ENG=("$HERE/vdec_engine_test.m" "$VDEC_SRC/vdec_engine.m" "$VDEC_SRC/vdec_deliver.m" "$VDEC_SRC/vdec_fmt.m" "$VDEC_SRC/vdec_avcc.c")
	clang -arch "$ARCH" "${OBJC[@]}" -DDH_TEST_HOOKS -I"$HERE" -I"$VDEC_SRC" "${ENG[@]}" -o "$B/engine" "${FW[@]}"
	clang -arch "$ARCH" -fobjc-arc -g -O1 -Wno-deprecated-declarations -fsanitize=address -DDH_TEST_HOOKS -I"$HERE" -I"$VDEC_SRC" \
	    "${ENG[@]}" -o "$B/engine_asan" "${FW[@]}"

	bad=0
	for c in $CLIPS; do
		clip=$T/clips/$c.mov
		"$FFPROBE" -v error -select_streams v:0 -show_entries packet=size,flags -of csv=p=0 "$clip" |
		    awk -F, '{ print $1, ($2 ~ /^K/) ? "K" : "_" }' >"$B/ff"
		run "$B/vref" samples "$clip" >"$B/smp"
		cmp -s "$B/ff" "$B/smp" || { echo "FAIL $ARCH $c: samples != ffprobe packets"; bad=1; }
		for fmt in 420v 420f BGRA; do
			run "$B/vref" reader "$fmt" "$clip" | cut -d' ' -f2- >"$B/ref"
			run "$B/vref" vt "$fmt" "$clip" >"$B/vt1"
			run "$B/vref" vt "$fmt" "$clip" >"$B/vt2"
			run "$B/vref" vt "$fmt" "$clip" sorted | cut -d' ' -f2- >"$B/vts"
			why=
			[ "$(wc -l <"$B/ref" | tr -d ' ')" = 60 ] || why="reader frame count"
			cmp -s "$B/vt1" "$B/vt2" || why="$why vt order unstable"
			cmp -s "$B/ref" "$B/vts" || why="$why vt != reader (sorted)"
			run "$B/driver" "$fmt" "$clip" >"$B/drv"
			run "$B/driver" "$fmt" "$clip" sorted | cut -d' ' -f2- >"$B/drv_sorted"
			cmp -s "$B/vt1" "$B/drv" || why="$why driver != vt (callback order)"
			cmp -s "$B/ref" "$B/drv_sorted" || why="$why driver != reader (sorted)"
			run "$B/engine" equiv "$fmt" "$clip" >"$B/eng"
			cmp -s "$B/vt1" "$B/eng" || why="$why engine != vt (callback order)"
			if [ -n "$why" ]; then
				echo "FAIL $ARCH $fmt $c:$why"
				bad=1
			fi
		done
	done
	for fmt in 420v 420f BGRA; do
		for group in "a b" "a c" "a e pal" "e_pc pal a"; do
			args=
			for c in $group; do args="$args $T/clips/$c.mov"; done
			# shellcheck disable=SC2086
			run "$B/engine" splice "$fmt" $args >"$B/sp" || { echo "FAIL $ARCH $fmt splice $group"; bad=1; continue; }
			k=0
			for c in $group; do
				run "$B/vref" reader "$fmt" "$T/clips/$c.mov" | cut -d' ' -f2- >"$B/ref"
				awk -v k="$k" '/^-- stats/ { s = 0; next } /^-- / { s = ($2 == k); next } s' "$B/sp" >"$B/seg"
				cmp -s "$B/ref" "$B/seg" || { echo "FAIL $ARCH $fmt splice $group: segment $k ($c) != reader"; bad=1; }
				k=$((k + 1))
			done
		done
	done
	run "$B/engine" self "$T/clips/a.mov" >/dev/null || { echo "FAIL $ARCH engine self test"; bad=1; }
	run "$B/engine_asan" self "$T/clips/a.mov" >/dev/null 2>"$B/asan.log" || { cat "$B/asan.log"; echo "FAIL $ARCH engine self test under ASan"; bad=1; }
	if [ "$ARCH" = "$HOST_ARCH" ]; then
		clang -arch "$ARCH" -fobjc-arc -g -O1 -Wno-deprecated-declarations -fsanitize=thread -DDH_TEST_HOOKS -I"$HERE" -I"$VDEC_SRC" \
		    "${ENG[@]}" -o "$B/engine_tsan" "${FW[@]}"
		"$B/engine_tsan" self "$T/clips/a.mov" >/dev/null 2>"$B/tsan.log" || { cat "$B/tsan.log"; echo "FAIL engine self test under TSan"; bad=1; }
		"$HERE/tsan_reuse.sh" "$T/clips/a.mov" || { echo "FAIL TSan early-reuse mutant"; bad=1; }
		leaks --atExit -- "$B/engine" self "$T/clips/a.mov" >"$B/leaks.log" 2>&1 || true
		grep -q " 0 leaks for 0 total leaked bytes" "$B/leaks.log" || { echo "FAIL engine leaks"; bad=1; }
	fi
	[ $bad = 0 ] || fail "$ARCH: mismatches"
	VDEC_SRC=$VDEC_SRC "$HERE/ctl.sh" "$T/clips/a.mov" "$ARCH" || fail "$ARCH: control-path test failed"
	VDEC_SRC=$VDEC_SRC "$HERE/core.sh" "$ARCH" || fail "$ARCH: control path behind the channel core failed"
	VDEC_SRC=$VDEC_SRC "$HERE/rings.sh" "$ARCH" || fail "$ARCH: rings test failed"
	VDEC_SRC=$VDEC_SRC "$HERE/e2e.sh" "$ARCH" "$T/clips" "$B/vref" || fail "$ARCH: end-to-end test failed"
	[ "$ARCH" != "$HOST_ARCH" ] || VDEC_SRC=$VDEC_SRC "$HERE/e2e.sh" "$ARCH" "$T/clips" "$B/vref" asan || fail "$ARCH: end-to-end test failed under ASan"
	echo "v2 host $ARCH OK (3 formats x $(echo $CLIPS | wc -w | tr -d " ") clips)"
done
