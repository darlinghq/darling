#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Generates the V2 H.264 clips a-f into DIR with host ffmpeg libx264 at fixed settings, so two runs give the same bytes:
# a 320x180 main (B-frames), b high (other SPS, same size), c 256x144 (size change), d all-intra, e VUI bt709 (e_pc: full range),
# pal bt470bg tags, k10 keyframe every 10 frames, f 200x112 (NV12 bytesPerRow 256, BGRA 832, so a hash that includes padding differs). Usage: clips.sh DIR
set -euo pipefail

FFMPEG=${FFMPEG:-$(command -v ffmpeg || true)}
FFPROBE=${FFPROBE:-$(command -v ffprobe || true)}
fail() { echo "clips: $*" >&2; exit 1; }
[ -n "$FFMPEG" ] && [ -x "$FFMPEG" ] || fail "ffmpeg not found (set FFMPEG)"
[ -n "$FFPROBE" ] && [ -x "$FFPROBE" ] || fail "ffprobe not found (set FFPROBE)"
"$FFMPEG" -hide_banner -encoders 2>/dev/null | grep -q libx264 || fail "this ffmpeg has no libx264"
[ $# = 1 ] || fail "usage: clips.sh DIR"
D=$1
mkdir -p "$D"

BF='bframes=2:b-adapt=0:scenecut=0:ref=2'
mkclip() { # name size profile x264-params extra-ffmpeg-args...
	local name=$1 size=$2 profile=$3 params=$4
	shift 4
	"$FFMPEG" -v error -y -f lavfi -i "testsrc2=size=$size:rate=30" -t 2 -pix_fmt yuv420p -c:v libx264 -threads 1 \
	    -preset medium -profile:v "$profile" -x264-params "$params" -map_metadata -1 -fflags +bitexact -flags:v +bitexact \
	    "$@" "$D/$name.mov"
}

mkclip a 320x180 main "$BF"
mkclip b 320x180 high 'bframes=3:ref=4'
mkclip c 256x144 main "$BF"
mkclip d 320x180 main 'keyint=1'
# Tagged twice: the x264 VUI in the stream and the container's colr atom, which is what AVFoundation reports.
BT709="$BF:colorprim=bt709:transfer=bt709:colormatrix=bt709"
mkclip e 320x180 main "$BT709" -colorspace bt709 -color_primaries bt709 -color_trc bt709
mkclip e_pc 320x180 main "$BT709:fullrange=on" -colorspace bt709 -color_primaries bt709 -color_trc bt709 -color_range pc
mkclip pal 320x180 main "$BF:colorprim=bt470bg:transfer=bt470bg:colormatrix=bt470bg" -colorspace bt470bg \
    -color_primaries bt470bg -color_trc gamma28
mkclip f 200x112 main "$BF"
# a keyframe every 10 frames, for the DISCONTINUITY-on-a-P-frame test
mkclip k10 320x180 main "$BF:keyint=10:min-keyint=10"

for c in a b c d e e_pc pal f k10; do
	[ -s "$D/$c.mov" ] || fail "$c.mov is empty"
	sizes=$("$FFPROBE" -v error -select_streams v:0 -show_entries packet=size -of csv=p=0 "$D/$c.mov")
	[ "$(echo "$sizes" | wc -l | tr -d ' ')" = 60 ] || fail "$c.mov does not have 60 packets"
	max=$(echo "$sizes" | sort -n | tail -1)
	[ "$max" -lt 32768 ] || fail "$c.mov has a $max byte sample, limit is 32767"
done

tag() { "$FFPROBE" -v error -select_streams v:0 -show_entries "stream=$2" -of csv=p=0 "$D/$1.mov"; }
for c in e e_pc pal; do
	want=bt709
	[ $c = pal ] && want=bt470bg
	for k in color_primaries color_transfer color_space; do
		[ "$(tag $c $k)" = "$want" ] || fail "$c.mov has $k=$(tag $c $k), want $want"
	done
done
[ "$(tag e_pc color_range)" = pc ] || fail "e_pc.mov is not full range"
