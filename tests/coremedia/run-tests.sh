#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# run-tests.sh [--sanitize] [--no-apple] [--archs "arm64 x86_64"]
# Builds Darling's CoreMedia and CoreVideo sources on this Mac against Apple's CoreFoundation, links the tests of
# tests/src listed below against them, and runs them on the host architecture and on x86_64 through Rosetta 2. The
# same tests are also linked against Apple's own CoreMedia and CoreVideo, as the oracle. A test passes when it exits
# 0 (their last lines differ: PASS, OK, FAILED). A pass only counts when the binary holds Darling's CM and CV code,
# which check_binding in common.sh proves with otool and nm. Environment: see common.sh.
. "$(dirname "${BASH_SOURCE[0]}")/common.sh"

tests="coremedia_attachments coremedia_block_buffer_ranges coremedia_block_buffer_segments
	coremedia_format_extension_keys coremedia_h264_parameter_sets coremedia_memorypool coremedia_objects
	coremedia_sample_buffer_data coremedia_simplequeue coremedia_time_dictionary coremedia_time
	corevideo_attachment_value_release corevideo_has_attachment corevideo_image_buffer_color_space
	corevideo_iosurface_pixel_buffer corevideo_pixel_buffer corevideo_pixel_buffer_guard corevideo_planar_bytes
	coreimage_planar_buffer_guard videotoolbox_pixel_transfer_planes videotoolbox_pixel_transfer_direct videotoolbox_encode_planes"
apple=1
while [ $# -gt 0 ]; do
	case $1 in
	--sanitize) COREMEDIA_SANITIZE=1; cflags="$cflags $sanitize_flags" ;;
	--no-apple) apple= ;;
	--archs) COREMEDIA_ARCHS=$2; shift ;;
	*) echo "usage: $0 [--sanitize] [--no-apple] [--archs ARCHS]" >&2; exit 2 ;;
	esac
	shift
done

for arch in $(host_archs); do
	objs=$work/objs_$arch bins=$work/bin_$arch
	mkdir -p "$bins"
	echo "== $arch: building Darling CoreMedia and CoreVideo${COREMEDIA_SANITIZE:+ (ASan, UBSan)}"
	build_objects "$arch" "$objs" || { fail "$arch: Darling objects do not build"; continue; }
	runs=
	for t in $tests; do
		if needs_ffmpeg "$t" && ! ffmpeg_for "$arch"; then
			note "$arch $t is not run: no FFmpeg libraries for $arch in $ffmpeg_prefix"
			continue
		fi
		runs="$runs $t"
		extra=$(link_extra "$arch" "$t")
		needs_ffmpeg "$t" && extra="$extra $(ffmpeg_flags)"
		par "$cc" -arch "$arch" $cflags $includes "$root/tests/src/$t.c" $(link_sources "$t") "$objs"/*.o $frameworks_link $extra \
			${COREMEDIA_BIND_APPLE:+-framework CoreMedia -framework CoreVideo} -o "$bins/$t.dar"
		[ -z "$apple" ] || ! needs_ffmpeg "$t" || continue
		[ -z "$apple" ] || par "$cc" -arch "$arch" -O1 -w -I"$frameworks/CoreVideo/private" -I"$frameworks/CoreImage/src" "$root/tests/src/$t.c" $(link_sources "$t") -framework CoreMedia \
			-framework CoreVideo $frameworks_link $extra -Wl,-U,_darling_cv_pixel_buffer_plane_storage -o "$bins/$t.apple"
	done
	par_wait || { fail "$arch: a test does not link"; continue; }

	dar_pass=0 apple_pass=0 napple=0 ntests=0
	for t in $runs; do
		ntests=$((ntests + 1))
		check_binding "$bins/$t.dar" "$arch $t"
		run_test 60 "$bins/$t.dar" >"$bins/$t.out" 2>&1
		rc=$?
		if [ $rc -eq 0 ]; then
			dar_pass=$((dar_pass + 1))
		else
			fail "$arch $t: Darling rc=$rc, $(grep -c FAIL "$bins/$t.out") FAIL lines"
			grep -E 'FAIL|ERROR|Sanitizer' "$bins/$t.out" | head -5
		fi
		[ -n "$apple" ] || continue
		! needs_ffmpeg "$t" || continue
		napple=$((napple + 1))
		if run_test 60 "$bins/$t.apple" >"$bins/$t.aout" 2>&1; then
			apple_pass=$((apple_pass + 1))
			! grep -qx "$arch $t" "$here/known_apple_failures.txt" ||
				note "$arch $t passes on Apple's frameworks but is listed as a known failure"
		elif ! grep -qx "$arch $t" "$here/known_apple_failures.txt"; then
			note "$arch $t fails on Apple's frameworks and is not in known_apple_failures.txt"
		fi
	done
	echo "$arch: Darling $dar_pass/$ntests${apple:+, Apple $apple_pass/$napple}"
done

finish run-tests
