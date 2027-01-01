#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# seam.sh check             two runs of this tree on the same clips must print the same, all clips must have been
#                           made and decoded, no frame may stay alive after its session, and a run with the
#                           sanitizers (ASan, UBSan) must print the same again and report nothing
# seam.sh run FILE          records this tree into FILE
# seam.sh diff TREE_A TREE_B  records two trees (each a directory holding VideoToolbox/, as src/frameworks does) on the
#                           same clips and shows the difference; exit 1 when there is one
# The clips are made here, at run time, with the ffmpeg on the PATH (libx264, libx265, mpeg4, mjpeg when it has them)
# from its test pattern; VT_CLIPS names a directory of clips to use instead. The recorder is seam.c, built for the
# host's architecture only.
. "$(dirname "${BASH_SOURCE[0]}")/common.sh"

arch=$(uname -m)
prefix=$(prefix_for "$arch")
[ -n "$prefix" ] || { echo "no $arch FFmpeg to link" >&2; exit 2; }
clips=${VT_CLIPS:-$work/clips}

make_clips() {
	local d=$1 src= x264="-c:v libx264 -pix_fmt yuv420p -x264-params threads=1:bframes=3:keyint=12:b-adapt=0"
	mkdir -p "$d"
	gen() { # gen <name> <size> <frames> <output options...>
		local name=$1 size=$2 frames=$3
		shift 3
		ffmpeg -v error -y -f lavfi -i "testsrc2=s=$size:r=25" -frames:v "$frames" "$@" "$d/$name" ||
			echo "note: no $name clip" >&2
	}
	gen avcc.mp4 96x64 30 $x264
	gen vui.mp4 96x64 20 $x264 -colorspace bt709 -color_primaries bt709 -color_trc bt709
	gen odd34.mp4 34x18 16 $x264
	gen odd66.mp4 66x34 16 $x264
	gen tall.mp4 320x264 12 $x264
	gen hevc.mp4 64x64 16 -c:v libx265 -pix_fmt yuv420p -tag:v hvc1 -x265-params log-level=error:frame-threads=1:bframes=3
	gen mpeg4.m4v 64x48 16 -c:v mpeg4 -f m4v
	gen mjpeg.mjpeg 64x48 12 -c:v mjpeg -pix_fmt yuvj420p -f mjpeg
	[ ! -f "$d/avcc.mp4" ] || ffmpeg -v error -y -i "$d/avcc.mp4" -c copy -bsf:v h264_mp4toannexb -f h264 "$d/avcc.h264"
}

# record <tree> <output> [sanitize]: builds the tree's objects and seam.c, runs it on the clips.
record() {
	local tree=$1 out=$2 dir=$work/rec_$(basename "$2")
	(
		set_tree "$tree"
		[ -z "$3" ] || cflags="$cflags -fsanitize=address,undefined -fno-sanitize-recover=all"
		build_objects "$arch" "$dir" && link_test "$arch" "$dir" "$prefix" "$here/seam.c" "$dir.exe" &&
			check_binding "$dir.exe" seam
	) || { fail "seam does not build for $tree"; return 1; }
	run_test 900 "$dir.exe" "$clips" >"$out" 2>"$out.err"
	local rc=$?
	[ $rc -eq 0 ] || { fail "seam exited $rc: $(grep -E 'missing|unreadable' "$out" | head -3) $(grep -m1 Sanitizer "$out.err") $(tail -3 "$out.err")"; return 1; }
}

[ -d "$clips" ] && [ -n "$VT_CLIPS" ] || make_clips "$clips"
case $1 in
check)
	record "$frameworks" "$work/a.txt" && record "$frameworks" "$work/b.txt" || finish seam
	cmp -s "$work/a.txt" "$work/b.txt" || { fail "two runs of one tree differ"; diff "$work/a.txt" "$work/b.txt" | head; }
	n=$(grep -c ' cb #' "$work/a.txt")
	[ "$n" -gt 200 ] || fail "only $n callbacks were recorded"
	[ "$(grep -c ' frames=' "$work/a.txt")" -eq 8 ] || fail "not all 8 clips were decoded"
	# A format that Darling learns to produce must be replaced in seam.c, or this case tests nothing.
	[ "$(grep -c '/unsupported create st=-' "$work/a.txt")" -eq 2 ] || fail "the unsupported format was accepted"
	! grep ' live=' "$work/a.txt" | grep -qv ' live=0$' || fail "a frame outlives its session: $(grep ' live=' "$work/a.txt" | grep -v ' live=0$' | head -2)"
	record "$frameworks" "$work/c.txt" sanitize && { cmp -s "$work/a.txt" "$work/c.txt" || fail "the sanitizer run prints something else"; }
	echo "$(wc -l <"$work/a.txt") lines, $n callbacks"
	finish seam ;;
run) record "$frameworks" "$2" "$VT_SEAM_SANITIZE" || exit 1 ;;
diff)
	record "$2" "$work/a.txt" && record "$3" "$work/b.txt" || exit 1
	diff "$work/a.txt" "$work/b.txt" && echo "same: $(wc -l <"$work/a.txt") lines" ;;
*) echo "usage: $0 check | run FILE | diff TREE_A TREE_B" >&2; exit 2 ;;
esac
