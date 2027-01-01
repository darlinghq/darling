# SPDX-License-Identifier: GPL-3.0-only
# Sourced by the scripts in this directory. Builds Darling's own VideoToolbox sources (src/frameworks/VideoToolbox/src,
# the C files) for the host, one architecture at a time, and links them with the tests of tests/src or with
# seam.c, against the host's CoreFoundation, CoreMedia, CoreVideo and FFmpeg. Host only, nothing here is part of a
# guest build. Darling's VTDecompressionSession*, VTSession* and VTCompressionSession* win over Apple's because the
# objects are linked into the executable (check_binding proves it).
#
# Environment: VT_FRAMEWORKS (a tree to test instead of src/frameworks, used by mutate.sh), VT_ARCHS, VT_SANITIZE,
# VT_FFMPEG_PREFIX (default: where pkg-config finds
# libavcodec, else /opt/homebrew), VT_X86_FFMPEG_PREFIX (an x86_64 FFmpeg; without one x86_64 is compiled, not run),
# VT_TMPDIR (where the scratch directory goes), HOST_CC.

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
root=$(cd "$here/../.." && pwd)
frameworks=${VT_FRAMEWORKS:-$root/src/frameworks}
cc=${HOST_CC:-clang}
export LC_ALL=C
work=$(mktemp -d "${VT_TMPDIR:-${TMPDIR:-/tmp}}/vt-host.XXXXXX") || exit 1
trap 'rm -rf "$work"' EXIT

ffmpeg_prefix=${VT_FFMPEG_PREFIX:-$(pkg-config --variable=prefix libavcodec 2>/dev/null)}
ffmpeg_prefix=${ffmpeg_prefix:-/opt/homebrew}
# set_tree <frameworks directory>: the tree whose VideoToolbox is built.
set_tree() {
	frameworks=$1
	vt=$frameworks/VideoToolbox
	includes="-I$here/cfruntime_shim -I$vt/include -I$vt/src -I$root/tests/src"
}
set_tree "$frameworks"
frameworks_link="-framework CoreFoundation -framework CoreMedia -framework CoreVideo -framework VideoToolbox
	-framework IOSurface -framework CoreGraphics"
cflags="-O1 -g -fno-omit-frame-pointer -w"
[ -z "$VT_SANITIZE" ] || cflags="$cflags -fsanitize=address,undefined -fno-sanitize-recover=all"

failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
note() { echo "NOTE: $*"; }
finish() { # finish <name> [summary]: the last line of a script
	[ $failures -eq 0 ] && echo "$1: ok${2:+, $2}" || echo "$1: $failures failure(s)${2:+, $2}"
	exit $((failures != 0))
}

host_archs() {
	if [ -n "$VT_ARCHS" ]; then
		echo $VT_ARCHS
		return
	fi
	local native
	native=$(uname -m)
	echo "$native"
	if [ "$native" != x86_64 ] && arch -x86_64 /usr/bin/true 2>/dev/null; then
		echo x86_64
	fi
}

# The FFmpeg prefix for an architecture, empty when there is none that can be linked and run.
prefix_for() {
	local arch=$1 p
	p=$ffmpeg_prefix
	[ "$arch" = "$(uname -m)" ] || p=$VT_X86_FFMPEG_PREFIX
	[ -n "$p" ] && lipo -archs "$p/lib/libavcodec.dylib" 2>/dev/null | grep -qw "$arch" && echo "$p"
}

# build_objects <arch> <directory>: every C file of VideoToolbox/src, and stubs.c.
build_objects() {
	local arch=$1 out=$2 f b
	mkdir -p "$out"
	for f in "$vt"/src/*.c; do
		b=$(basename "$f" .c)
		"$cc" -arch "$arch" $cflags $includes -I"$ffmpeg_prefix/include" -c "$f" -o "$out/$b.o" || return 1
	done
	"$cc" -arch "$arch" $cflags -c "$here/stubs.c" -o "$out/stubs.o" || return 1
}

# link_test <arch> <objects> <prefix> <source> <output> [extra flags]
link_test() {
	local arch=$1 objs=$2 prefix=$3 src=$4 exe=$5
	shift 5
	"$cc" -arch "$arch" $cflags $includes -I"$ffmpeg_prefix/include" "$src" "$objs"/*.o -L"$prefix/lib" \
		-Wl,-rpath,"$prefix/lib" -lavformat -lavcodec -lavutil -lswscale $frameworks_link "$@" -o "$exe"
}

# check_binding <executable> <label>: the session API must be Darling's, defined inside the executable, and FFmpeg
# must be linked.
check_binding() {
	local exe=$1 label=$2 s
	for s in VTDecompressionSessionCreate VTDecompressionSessionDecodeFrame VTSessionSetProperty; do
		nm -g "$exe" | grep -q " T _$s\$" || fail "$label: $s is not defined in the executable (Apple's would win)"
	done
	otool -L "$exe" | grep -q libavcodec || fail "$label: the executable does not link libavcodec"
}

# run_test <seconds> <command...>: runs with a time limit; 124 when it expires.
run_test() {
	local limit=$1
	shift
	perl -e 'alarm shift; exec @ARGV or exit 127' "$limit" "$@"
	local rc=$?
	[ $rc -ne 142 ] || rc=124
	return $rc
}
