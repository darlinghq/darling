# SPDX-License-Identifier: GPL-3.0-only
# Sourced by run-tests.sh, run-diff.sh and mutate.sh: builds Darling's CoreMedia and CoreVideo sources for the host,
# one file at a time and two compilers at most, into a mktemp directory that is removed on exit. Host only: it uses
# the SDK's CoreFoundation, IOSurface and CoreGraphics. Nothing here is part of a guest build.
#
# Environment: COREMEDIA_ARCHS (default: the host's, and x86_64 under Rosetta 2 when present), COREMEDIA_SANITIZE,
# COREMEDIA_FRAMEWORKS (a tree to test instead of src/frameworks, used by mutate.sh), HOST_CC.

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
root=$(cd "$here/../.." && pwd)
frameworks=${COREMEDIA_FRAMEWORKS:-$root/src/frameworks}
cc=${HOST_CC:-clang}
work=$(mktemp -d "${TMPDIR:-/tmp}/coremedia-host.XXXXXX") || exit 1
trap 'rm -rf "$work"' EXIT
# sort and comm must agree on the order, here and in the lists in this directory
export LC_ALL=C

cm_sources="CMTime CMTimeRange CMTimeMapping CMSampleBuffer CMCore CMAttachment CMParameterSets CMMemoryPool
	CMSimpleQueue CoreMedia"
cv_sources="CVPixelBuffer CVPixelFormatDescription constants CVHostTime"
frameworks_link="-framework CoreFoundation -framework IOSurface -framework CoreGraphics"
includes="-I$here/cfruntime_shim -I$frameworks/CoreMedia/include -I$frameworks/CoreVideo/include
	-I$frameworks/CoreMedia/src -I$frameworks/CoreVideo/src -I$frameworks/CoreVideo/private -I$frameworks/CoreImage/src
	-I$frameworks/VideoToolbox/include -I$frameworks/VideoToolbox/src"

sanitize_flags="-fsanitize=address,undefined -fno-sanitize-recover=all"
cflags="-O1 -g -fno-omit-frame-pointer -w"
[ -z "$COREMEDIA_SANITIZE" ] || cflags="$cflags $sanitize_flags"

failures=0
not_judged=
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
note() { echo "NOTE: $*"; }

# The host's own architecture, and x86_64 through Rosetta 2 when it is there.
host_archs() {
	if [ -n "$COREMEDIA_ARCHS" ]; then
		echo $COREMEDIA_ARCHS
		return
	fi
	local native
	native=$(uname -m)
	echo "$native"
	if [ "$native" != x86_64 ] && arch -x86_64 /usr/bin/true 2>/dev/null; then
		echo x86_64
	fi
}

njobs=0
par() { # par <command...>: in the background, never more than two at once
	{ "$@" || touch "$work/failed"; } &
	njobs=$((njobs + 1))
	[ $((njobs % 2)) -ne 0 ] || wait
}
par_wait() {
	wait
	njobs=0
	if [ -e "$work/failed" ]; then
		rm -f "$work/failed"
		return 1
	fi
}

# build_objects <arch> <directory>: Darling's objects, plus gl_type_ids.c. COREMEDIA_NO_GL_STUB and
# COREMEDIA_BIND_APPLE (CMTime.c left out, the tests then linked against Apple's frameworks too) exist for
# mutate.sh only.
build_objects() {
	local arch=$1 out=$2 f
	mkdir -p "$out"
	for f in $cm_sources; do
		[ -z "$COREMEDIA_BIND_APPLE" ] || [ "$f" != CMTime ] || continue
		par "$cc" -arch "$arch" $cflags $includes -c "$frameworks/CoreMedia/src/$f.c" -o "$out/$f.o"
	done
	for f in $cv_sources; do
		par "$cc" -arch "$arch" $cflags $includes -c "$frameworks/CoreVideo/src/$f.c" -o "$out/$f.o"
	done
	[ -n "$COREMEDIA_NO_GL_STUB" ] || par "$cc" -arch "$arch" $cflags $includes -c "$here/gl_type_ids.c" \
		-o "$out/gl_type_ids.o"
	par_wait
}

# These two need -no_fixup_chains on arm64 (found by linking them without it).
link_extra() { # link_extra <arch> <test>
	case $2 in
	coremedia_objects | coremedia_block_buffer_segments)
		[ "$1" != arm64 ] || echo -Wl,-no_fixup_chains
		;;
	videotoolbox_pixel_transfer_direct)
		echo "-Dav_buffer_create(...)=darling_test_buffer_create(__VA_ARGS__)"
		;;
	esac
}

# link_sources <test>: Darling sources that the test needs besides CoreMedia and CoreVideo. They are compiled with the
# test, also for the oracle build against Apple's frameworks.
link_sources() {
	case $1 in
	coreimage_planar_buffer_guard) echo "$frameworks/CoreImage/src/CIPlanarBuffer.m" ;;
	videotoolbox_pixel_transfer_planes) echo "$frameworks/VideoToolbox/src/VTPixelTransferSession.c $here/vt_host_stubs.c" ;;
	videotoolbox_pixel_transfer_direct) echo "$frameworks/VideoToolbox/src/VTPixelTransferSession.c $here/vt_host_stubs.c" ;;
	videotoolbox_encode_planes) echo "$frameworks/VideoToolbox/src/VTCompressionSession.c $frameworks/VideoToolbox/src/VTPixelTransferSession.c $here/vt_host_stubs.c" ;;
	esac
}

# Tests that compile VideoToolbox's pixel transfer session need FFmpeg's libswscale and libavutil for the architecture
# (COREMEDIA_FFMPEG, /opt/homebrew by default). They are left out, with a note, where there are none. There is no oracle
# run for them: Apple's VideoToolbox does not say what it does with a buffer that is not valid.
ffmpeg_prefix=${COREMEDIA_FFMPEG:-/opt/homebrew}
needs_ffmpeg() { case $1 in videotoolbox_pixel_transfer_planes | videotoolbox_pixel_transfer_direct | videotoolbox_encode_planes) return 0 ;; esac; return 1; }
ffmpeg_for() { lipo -archs "$ffmpeg_prefix/lib/libswscale.dylib" 2>/dev/null | grep -qw "$1"; }
ffmpeg_flags() { echo "-I$ffmpeg_prefix/include -L$ffmpeg_prefix/lib -lswscale -lavutil -lavcodec -Wl,-rpath,$ffmpeg_prefix/lib"; }

# run_test <seconds> <program> [args]: a program that hangs is killed after the time.
run_test() {
	local seconds=$1
	shift
	perl -e 'alarm shift; exec @ARGV' "$seconds" "$@"
}

# A binary that imports CoreMedia or CoreVideo from Apple, or lacks Darling's definitions, proves nothing: the calls
# would bind to Apple's code. Checked on the binary itself, with otool and nm.
check_binding() { # check_binding <binary> <label>
	local bin=$1 label=$2 defined
	if otool -L "$bin" | grep -E 'CoreMedia|CoreVideo' >/dev/null; then
		fail "$label links Apple's CoreMedia or CoreVideo"
		return
	fi
	if nm -m "$bin" | grep -E 'undefined .*_k?C[MV]' >/dev/null; then
		fail "$label imports CM or CV symbols: $(nm -m "$bin" | grep -E 'undefined .*_k?C[MV]' | head -3 | tr '\n' ' ')"
		return
	fi
	defined=$(nm -g --defined-only "$bin" | grep -cE ' [TDS] _k?C[MV]')
	[ "$defined" -gt 100 ] || fail "$label defines only $defined CM or CV symbols"
}

# finish <runner name>: exit 1 on a failure, 77 (ctest's skip) when only some comparisons could not be judged here.
finish() {
	if [ $failures -ne 0 ]; then
		echo "$1 FAILED ($failures)"
		exit 1
	fi
	if [ -n "$not_judged" ]; then
		echo "$1 SKIPPED:$not_judged"
		exit 77
	fi
	echo "$1 OK"
}
