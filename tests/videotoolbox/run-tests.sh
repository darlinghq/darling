#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# run-tests.sh [--sanitize] [--archs "arm64 x86_64"] [--print]
# Links the decode tests of tests/src against Darling's VideoToolbox objects, runs them on the host, and compares what
# they did with baseline.txt: the exit status of each test, every FAIL line and every SKIP line with its count, each with
# the reason it is expected. A line that is new or gone is a failure of this script, so a refactoring of VTSessions.c
# is judged by "the baseline did not move", not by "everything passes". x86_64 is compiled, and run only when
# VT_X86_FFMPEG_PREFIX names an x86_64 FFmpeg. --print writes the observed lines and stops (to make a new baseline).
# A check that a test skips is not a pass. Skips that always happen on a Mac are in the baseline, with the reason. A
# timing check that is skipped because the machine is loaded depends on the load, not on the code: it is counted, named
# on the last line and not compared, and a run with such a skip has not proven that check.
# The tests encode their streams with Darling's own VTCompressionSession: a 33x19 stream needs an encoder that keeps the
# size.
# Environment: see common.sh.
. "$(dirname "${BASH_SOURCE[0]}")/common.sh"

tests="ffmpeg_decode sessions decode_threads decode_rgb_conversion decode_iosurface_fallback decode_order"
print=
while [ $# -gt 0 ]; do
	case $1 in
	--sanitize) cflags="$cflags -fsanitize=address,undefined -fno-sanitize-recover=all" ;;
	--archs) VT_ARCHS=$2; shift ;;
	--print) print=1 ;;
	*) echo "usage: $0 [--sanitize] [--archs ARCHS] [--print]" >&2; exit 2 ;;
	esac
	shift
done
baseline=$here/baseline.txt
load_skips=

# observed <test> <exit status> <output file>: the lines compared with the baseline, without their reasons.
observed() {
	printf '%s\texit\t%s\n' "$1" "$2"
	grep '^SKIP' "$3" | grep -v 'machine is loaded' | sed -E 's/\([^)]*\)//; s/ +$//' | sort | uniq -c |
		sed -E 's/^ *([0-9]+) (.*)$/\2\t\1/' | while IFS=$'\t' read -r text count; do
		printf '%s\tskip\t%s\t%s\n' "$1" "$count" "$text"
	done
	grep '^FAIL' "$3" | sed -E 's/0x[0-9a-f]+/ADDR/g' | sort | uniq -c |
		sed -E 's/^ *([0-9]+) (.*)$/\2\t\1/' | while IFS=$'\t' read -r text count; do
		printf '%s\tfail\t%s\t%s\n' "$1" "$count" "$text"
	done
}

for arch in $(host_archs); do
	objs=$work/objs_$arch bins=$work/bin_$arch
	mkdir -p "$bins"
	prefix=$(prefix_for "$arch")
	echo "== $arch: building Darling's VideoToolbox${VT_SANITIZE:+ (sanitizers)}"
	build_objects "$arch" "$objs" || { fail "$arch: the VideoToolbox sources do not build"; continue; }
	if [ -z "$prefix" ]; then
		for t in $tests; do
			"$cc" -arch "$arch" $cflags $includes -I"$ffmpeg_prefix/include" -c "$root/tests/src/videotoolbox_$t.c" \
				-o "$bins/$t.o" || fail "$arch $t: does not compile"
		done
		note "$arch: no $arch FFmpeg (VT_X86_FFMPEG_PREFIX), compiled only"
		continue
	fi
	for t in $tests; do
		link_test "$arch" "$objs" "$prefix" "$root/tests/src/videotoolbox_$t.c" "$bins/$t" ||
			fail "$arch $t: does not link"
	done
	link_test "$arch" "$objs" "$prefix" "$root/tests/src/videotoolbox_decode_iosurface_fallback.c" \
		"$bins/companion.dylib" -dynamiclib -DIOSURFACE_FAULT_COMPANION 2>/dev/null ||
		link_test "$arch" /dev/null "$prefix" "$root/tests/src/videotoolbox_decode_iosurface_fallback.c" \
			"$bins/companion.dylib" -dynamiclib -DIOSURFACE_FAULT_COMPANION || fail "$arch: no companion dylib"
	: >"$work/observed_$arch"
	for t in $tests; do
		[ -x "$bins/$t" ] || continue
		check_binding "$bins/$t" "$arch $t"
		extra=
		[ "$t" != decode_iosurface_fallback ] || extra=$bins/companion.dylib
		run_test 600 "$bins/$t" $extra >"$bins/$t.out" 2>&1
		observed "$t" $? "$bins/$t.out" >>"$work/observed_$arch"
		grep -h '^SKIP' "$bins/$t.out" | sed "s/^/NOTE: $t: /"
		load_skips="$load_skips$(grep -h '^SKIP.*machine is loaded' "$bins/$t.out" | sed "s/.*/ $t/")"
	done
	if [ -n "$print" ]; then
		cat "$work/observed_$arch"
		exit 0
	fi
	# Lines of the baseline are "test exit N reason" and "test fail COUNT text reason"; compare all but the reason.
	grep -v '^#' "$baseline" | awk -F'\t' '$2 == "exit" { print $1 "\t" $2 "\t" $3; next }
		{ print $1 "\t" $2 "\t" $3 "\t" $4 }' | sort >"$work/expected"
	sort "$work/observed_$arch" >"$work/actual"
	if ! diff "$work/expected" "$work/actual" >"$work/delta"; then
		fail "$arch: the results differ from $(basename "$baseline") (< expected, > observed)"
		cat "$work/delta"
	fi
done

loaded=$(echo $load_skips | wc -w | tr -d ' ')
skipped=$(cat "$work"/observed_* 2>/dev/null | awk -F'\t' '$2 == "skip" { n += $3 } END { print n + 0 }')
finish run-tests "skipped checks: $skipped always (baseline), $loaded for load${load_skips:+ (}${load_skips# }${load_skips:+)}"
