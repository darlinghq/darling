#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# V0 of the video ladder: upstream qt_mov_probe.c, built for the guest, demuxes uncompressed .mov clips under dyld + launch on
# the private libSystem and agrees with AVFoundation on the host. Diff A: raw sample table vs AVSampleCursor. Diff B: edit-applied
# timeline vs AVAssetReader. Mutation probes must each break one check. V0_HOST_SMOKE=1 runs only the host side (x86_64 hosts).
# Needs ffmpeg, clang, the macOS SDK and, as libsystem_helpers.sh, MUSL and PREBUILT_DYLD_DIR when not under build-macos/.
set -euo pipefail

VHERE=$(cd "$(dirname "$0")" && pwd)
QT_SRC=${QT_SRC:-$VHERE/../../../../src/frameworks/QuickTime/src}
FFMPEG=${FFMPEG:-$(command -v ffmpeg || true)}
. "$VHERE/../../../../src/startup/mldr/macos/host/host_arch.sh"
SMOKE=${V0_HOST_SMOKE:-0}

fail() { echo "v0: $*" >&2; exit 1; }

[ -n "$FFMPEG" ] && [ -x "$FFMPEG" ] || fail "ffmpeg not found (set FFMPEG)"
for f in qt_mov_probe.c qt_mov_probe.h; do [ -f "$QT_SRC/$f" ] || fail "missing $QT_SRC/$f"; done
grep -q qt_mov_track_samples "$QT_SRC/qt_mov_probe.h" || fail "tree lacks qt_mov_track_samples"
[ "$(sysctl -n sysctl.proc_translated 2>/dev/null || echo 0)" = 1 ] && echo "host: $HOST_ARCH under Rosetta 2"
# movdump is an arm64 guest, run natively, so the full run needs an arm64 host; V0_HOST_SMOKE=1 runs the host side elsewhere.
[ "$SMOKE" = 1 ] || require_host_arch arm64 "arm64 guests on other hosts need the dynarmic adapter, not available yet"

T=$(mktemp -d "${TMPDIR:-/tmp}/v0.XXXXXX")
trap 'rm -rf "$T"' EXIT
R=$T/root
mkdir -p "$R/usr/lib" "$R/app" "$R/data"

if [ "$SMOKE" != 1 ]; then
	OUT=$T/out
	. "$VHERE/../mach_common.sh"
	mach_build
	DYLD_DIR=$REPO/src/startup/mldr/macos/dyld-port
	PREBUILT_DYLD_DIR=${PREBUILT_DYLD_DIR:-${DYLD_OUT:-$REPO/build-macos/dyld/out}}
	TL=$T/launch.d
	mkdir -p "$TL"
	if [ ! -x "$PREBUILT_DYLD_DIR/dyld" ]; then
		OUT=$T/dyld "$DYLD_DIR/build.sh" >"$TL/dyld.build" 2>&1 || { tail -20 "$TL/dyld.build"; exit 2; }
		PREBUILT_DYLD_DIR=$T/dyld
	fi
	# These steps repeat libsystem_helpers.sh, which runs its tests when sourced, so it cannot supply them.
	CF=(-arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
	for f in "$MLDR/macho_map.c" "$MLDR/gmem.c" "$DYLD_DIR/launch.c"; do
		clang "${CF[@]}" -c "$f" -o "$TL/$(basename "$f" .c).o"
	done
	clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$TL"/macho_map.o "$TL"/gmem.o "$TL"/launch.o -o "$TL/launch"
	cp "$PREBUILT_DYLD_DIR/dyld" "$TL/dyld"
	codesign -s - -f "$TL/launch" "$TL/dyld" 2>/dev/null
	cp "$MD/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
	R=$(cd "$R" && pwd -P)
fi

VIDREF=$T/vidref
MOVDUMP=movdump
GUEST_ERR=$T/guest.err
HOST_ERR=$T/host.err

build_vidref() { # source output
	clang -arch "$HOST_ARCH" -fobjc-arc -O2 -Wall -Wextra -Werror -Wno-deprecated-declarations "$1" -o "$2" \
	    -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework Foundation
}

build_movdump() { # source name: guest binary in the root
	local gf=(-arch arm64 -O2 -ffreestanding -fno-builtin -nostdlibinc) # arch-lint: guest
	clang "${gf[@]}" -I"$LIBSYS_DIR/libc/include" \
	    -Wall -Wextra -Werror -fno-stack-protector -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains \
	    -L"$MD/tbd" -lSystem -I"$QT_SRC" "$1" "$QT_SRC/qt_mov_probe.c" -o "$R/app/$2"
	codesign -s - -f "$R/app/$2" 2>/dev/null
}

# The host seam: the arm64 guest runs natively only on an arm64 host.
run_movdump() { # mode clip
	require_host_arch arm64 "arm64 guests on other hosts need the dynarmic adapter, not available yet"
	bound "$TL/launch" --root "$R" "$TL/dyld" "$R/app/$MOVDUMP" "$1" "$2"
}

make_clip() { # name frames size extra-ffmpeg-args...; RATE overrides the frame rate
	local name=$1 frames=$2 size=$3
	shift 3
	"$FFMPEG" -v error -y -f lavfi \
	    -i "nullsrc=s=$size:r=${RATE:-25},format=yuv444p,geq=lum='if(lt(X,2),if(eq(X,0),mod(N,256),floor(N/256)),mod(X*3+Y*5+N*37,256))':cb='mod(X+N*11,256)':cr='mod(Y+N*7,256)'" \
	    -frames:v "$frames" "$@" -pix_fmt uyvy422 -c:v rawvideo -tag:v 2vuy "$R/data/$name.mov"
}

# patch_elst SRC DST MT_HALVES CUT_HALVES RATE [RAW_MEDIA_TIME]: ffmpeg cannot write these edits for all-intra raw video,
# so rewrite the second elst entry of a clip made with an empty edit first (clip c). The entry's media_time becomes MT_HALVES
# half frames into the media (or RAW_MEDIA_TIME ticks) and its duration shrinks by CUT_HALVES half frames. Sizes do not change.
patch_elst() {
	python3 -I - "$@" <<'PY'
import struct, sys
src, dst, mt_halves, cut_halves, rate = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])
raw = int(sys.argv[6]) if len(sys.argv) > 6 else None
b = bytearray(open(src, "rb").read())

def boxes(start, end):
    i = start
    while i < end:
        size, tag = struct.unpack(">I4s", b[i:i + 8])
        hdr = 8
        if size == 1:
            size, hdr = struct.unpack(">Q", b[i + 8:i + 16])[0], 16
        elif size == 0:
            size = end - i
        assert hdr <= size and i + size <= end
        yield tag, i + hdr, i + size
        i += size

def one(start, end, tag):
    found = [x for x in boxes(start, end) if x[0] == tag]
    assert len(found) == 1, tag
    return found[0][1], found[0][2]

def timescale(start):
    assert b[start] == 0
    return struct.unpack(">I", b[start + 12:start + 16])[0]

moov = one(0, len(b), b"moov")
mvts = timescale(one(*moov, b"mvhd")[0])
trak = one(*moov, b"trak")
mdia = one(*trak, b"mdia")
mts = timescale(one(*mdia, b"mdhd")[0])
elst = one(*one(*trak, b"edts"), b"elst")[0]
version, count = struct.unpack(">II", b[elst:elst + 8])
assert version == 0 and count == 2
e = elst + 8
d0, m0, r0 = struct.unpack(">IiI", b[e:e + 12])
d1, m1, r1 = struct.unpack(">IiI", b[e + 12:e + 24])
assert m0 == -1 and m1 == 0 and mts % 50 == 0 and mvts % 50 == 0
struct.pack_into(">IiI", b, e + 12, d1 - cut_halves * (mvts // 50),
    raw if raw is not None else mt_halves * (mts // 50), rate)
open(dst, "wb").write(b)
PY
}

# a: 400 frames of 64x48 make ffmpeg's chunk cap give stsc runs of 170 and 60 samples.
# b: setpts gives 12 distinct stts deltas. c: output_ts_offset gives an empty edit then media_time 0.
# i: 30000/1001 fps with a 1000 movie timescale, so times are not whole movie ticks. n: no elst at all.
make_clip a 400 64x48
make_clip b 13 64x48 -vf 'setpts=N*N*100' -fps_mode passthrough -video_track_timescale 1000
make_clip c 12 64x48 -output_ts_offset 0.5
RATE=30000/1001 make_clip i 24 64x48 -output_ts_offset 0.5 -movie_timescale 1000
make_clip n 12 64x48 -use_editlist 0
! LC_ALL=C grep -q elst "$R/data/n.mov" || fail "clip n has an elst"
# d: media_time 2 frames. e: media_time half a frame (inside a sample). f: edit 5 frames short of the media.
# g: rate 2 (negative). h: media_time -2 (negative).
patch_elst "$R/data/c.mov" "$R/data/d.mov" 4 4 65536
patch_elst "$R/data/c.mov" "$R/data/e.mov" 1 1 65536
patch_elst "$R/data/c.mov" "$R/data/f.mov" 0 10 65536
patch_elst "$R/data/c.mov" "$R/data/g.mov" 0 0 131072
patch_elst "$R/data/c.mov" "$R/data/h.mov" 0 0 65536 -2

build_vidref "$VHERE/vidref.m" "$VIDREF"
for c in a b c d e f i; do "$VIDREF" assert-$c "$R/data/$c.mov" || fail "clip $c has the wrong shape"; done

CLIPS="a b c d e f i n"

# diff_mode A|B: 0 identical, 1 some clip differs with both sides exiting 0, 2 a side crashed or exited nonzero
diff_mode() {
	local mode=table differs=0 broken=0 c
	[ "$1" = B ] && mode=timeline
	for c in $CLIPS; do
		if ! "$VIDREF" $mode "$R/data/$c.mov" >"$T/$c.$mode.host" 2>"$HOST_ERR"; then
			echo "vidref $mode $c failed: $(cat "$HOST_ERR")" >&2
			broken=1
			continue
		fi
		if ! run_movdump $mode "$R/data/$c.mov" >"$T/$c.$mode.guest" 2>"$GUEST_ERR"; then
			echo "movdump $mode $c failed: $(cat "$GUEST_ERR")" >&2
			broken=1
			continue
		fi
		[ -s "$T/$c.$mode.host" ] || { echo "vidref $mode $c printed nothing" >&2; broken=1; continue; }
		if ! diff "$T/$c.$mode.host" "$T/$c.$mode.guest" >"$T/$c.$mode.diff"; then
			echo "diff $1 differs on clip $c" >&2
			differs=1
		fi
	done
	[ $broken = 0 ] || return 2
	return $differs
}

# neg_check CLIP MESSAGE: 0 movdump rejects the clip with MESSAGE, 1 it accepts it, 2 it fails some other way
neg_check() {
	local rc=0
	run_movdump timeline "$R/data/$1.mov" >"$T/neg.out" 2>"$GUEST_ERR" || rc=$?
	[ $rc != 0 ] || return 1
	grep -q "$2" "$GUEST_ERR" || { echo "movdump rc=$rc without '$2': $(cat "$GUEST_ERR")" >&2; return 2; }
}

check_A() { diff_mode A; }
check_B() { diff_mode B; }
check_rate() { neg_check g "unsupported edit rate"; }
check_media_time() { neg_check h "invalid media_time"; }

smoke() {
	local c m
	for c in $CLIPS; do
		for m in table timeline; do
			"$VIDREF" $m "$R/data/$c.mov" >"$T/$c.$m.host"
			[ -s "$T/$c.$m.host" ] || fail "vidref $m $c printed nothing"
		done
	done
	echo "v0 host smoke OK ($HOST_ARCH: vidref, clips a b c d e f i n)"
}

if [ "$SMOKE" = 1 ]; then
	smoke
	exit 0
fi

build_movdump "$VHERE/movdump.c" "$MOVDUMP"
for check in check_A check_B check_rate check_media_time; do
	rc=0
	$check || rc=$?
	[ $rc = 0 ] || fail "$check failed (rc $rc)"
done
echo "diff A ok, diff B ok, negative checks ok (clips $CLIPS, guest movdump)"

mutate() { # name file check sed-expr...: the check must report 1
	local name=$1 file=$2 check=$3 src=$T/mut.$2 rc=0
	shift 3
	cp "$VHERE/$file" "$src"
	for e in "$@"; do sed -i.bak "$e" "$src"; done
	rm -f "$src.bak"
	cmp -s "$VHERE/$file" "$src" && fail "mutation $name did not change $file"
	local saved_v=$VIDREF saved_m=$MOVDUMP
	case $file in
	vidref.m) VIDREF=$T/vidref.mut; build_vidref "$src" "$VIDREF" ;;
	movdump.c) MOVDUMP=movdump.mut; build_movdump "$src" "$MOVDUMP" ;;
	esac
	$check 2>"$T/mut.log" || rc=$?
	VIDREF=$saved_v MOVDUMP=$saved_m
	case $rc in
	1) echo "mutation $name caught" ;;
	0) fail "mutation $name NOT caught by $check" ;;
	*) cat "$T/mut.log" >&2; fail "mutation $name broken (rc $rc): a side crashed or exited nonzero" ;;
	esac
}

mutate vidref-drops-last-sample vidref.m check_A 's/i < lines.count; i++)/i + 1 < lines.count; i++)/'
mutate movdump-ignores-stco movdump.c check_A 's/(unsigned long long)sm->items\[i\].offset/0ULL/'
mutate movdump-time-plus-one movdump.c check_A 's/print_rat(sm->items\[i\].time, /print_rat(sm->items[i].time + 1, /'
mutate movdump-skips-edit-mapping movdump.c check_B \
    's/if (qt_mov_track_edits(file, len, ti, ed, MAX_EDITS, &ned))/if (qt_mov_track_edits(file, len, ti, ed, MAX_EDITS, \&ned) || (ed[0].duration = 0xffffffffu, ed[0].media_time = 0, ned = 1, 0))/'
mutate movdump-keeps-samples-before-media-time movdump.c check_B 's/if (addu(t, sample_duration(sm, tr->media_duration, i)) <= mt)/if (0)/'
mutate movdump-drops-sample-containing-media-time movdump.c check_B \
    's/if (addu(t, sample_duration(sm, tr->media_duration, i)) <= mt)/if (1)/'
mutate movdump-ignores-edit-truncation movdump.c check_B 's/if (mulu(delta, mvts) >= mulu(ed\[e\].duration, mts))/if (0)/'
mutate movdump-rounds-to-movie-timescale movdump.c check_B \
    's|print_rat(addu(mulu(movie_t, mts), mulu(delta, mvts)), mulu(mvts, mts));|print_rat(addu(movie_t, mulu(delta, mvts) / mts), mvts);|'
mutate movdump-no-elst-duration-zero movdump.c check_B 's|ed\[0\].duration = (uint32_t)(d / tr->media_time_scale);|ed[0].duration = 0;|'
mutate movdump-accepts-edit-rate movdump.c check_rate 's/if (ed\[e\].rate != 0x10000)/if (0)/'
mutate movdump-accepts-bad-media-time movdump.c check_media_time 's/if (ed\[e\].media_time < -1)/if (0)/'

echo "v0 OK"
