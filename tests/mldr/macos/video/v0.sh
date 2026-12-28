#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# V0 of the video ladder: upstream qt_mov_probe.c, built for the guest, demuxes uncompressed .mov clips under dyld + launch on
# the private libSystem and agrees with AVFoundation on the host. Diff A: raw sample table vs AVSampleCursor. Diff B: edit-applied
# timeline vs AVAssetReader. Mutation probes must each break one check. V0_HOST_SMOKE=1 runs only the host side (x86_64 hosts).
# Needs ffmpeg, clang, the macOS SDK and, as libsystem_helpers.sh, MUSL and PREBUILT_DYLD_DIR when not under build-macos/.
# V0_GUEST=native (default) is the arm64 guest; V0_GUEST=x86_64 or i386 is rung V1: the same guest source and checks, built for the
# private libSystem of that arch and run by fex_host (FEX) on an arm64 host. They need MUSL and a FEX build in FEX_OUT (default
# build-macos/fex; this script never builds one, run emu/fex/macos/run.sh); i386 also needs the cctools-port ld64 in LD64.
set -euo pipefail
export GIT_OPTIONAL_LOCKS=0 # libc/fetch.sh runs git status in the shared musl checkout

VHERE=$(cd "$(dirname "$0")" && pwd)
QT_SRC=${QT_SRC:-$VHERE/../../../../src/frameworks/QuickTime/src}
FFMPEG=${FFMPEG:-$(command -v ffmpeg || true)}
. "$VHERE/../../../../src/startup/mldr/macos/host/host_arch.sh"
SMOKE=${V0_HOST_SMOKE:-0}

fail() { echo "v0: $*" >&2; exit 1; }
GUEST=${V0_GUEST:-native}
case $GUEST in native | x86_64 | i386) ;; *) fail "V0_GUEST must be native (the arm64 guest), x86_64 or i386" ;; esac

[ -n "$FFMPEG" ] && [ -x "$FFMPEG" ] || fail "ffmpeg not found (set FFMPEG)"
for f in qt_mov_probe.c qt_mov_probe.h; do [ -f "$QT_SRC/$f" ] || fail "missing $QT_SRC/$f"; done
grep -q qt_mov_track_samples "$QT_SRC/qt_mov_probe.h" || fail "tree lacks qt_mov_track_samples"
[ "$(sysctl -n sysctl.proc_translated 2>/dev/null || echo 0)" = 1 ] && echo "host: $HOST_ARCH under Rosetta 2"
# movdump is an arm64 guest, run natively, so the full run needs an arm64 host; V0_HOST_SMOKE=1 runs the host side elsewhere.
[ "$SMOKE" = 1 ] || require_host_arch arm64 "$GUEST guests need an arm64 host (arm64 natively, x86_64 and i386 under FEX); other hosts need the dynarmic adapter"

T=$(mktemp -d "${TMPDIR:-/tmp}/v0.XXXXXX")
trap '[ -n "${V0_KEEP:-}" ] || rm -rf "$T"' EXIT
R=$T/root
mkdir -p "$R/usr/lib" "$R/app" "$R/data"

if [ "$SMOKE" != 1 ] && [ "$GUEST" != native ]; then
	REPO=$(cd "$VHERE/../../../.." && pwd)
	MLDR=$REPO/src/startup/mldr/macos
	LIBSYS_DIR=$MLDR/libsystem
	FEX_DIR=$REPO/src/startup/mldr/emu/fex/macos
	FEX_OUT=${FEX_OUT:-$REPO/build-macos/fex}
	export MUSL=${MUSL:-$REPO/build-macos/musl}
	if [ "$GUEST" = i386 ]; then
		LD64=${LD64:-$REPO/build-macos/toolchain/prefix/bin/powerpc-apple-darwin8-ld}
		[ -x "$LD64" ] || fail "no cctools-port ld64 at $LD64 (set LD64, or build it with tests/mldr/macos/probes/toolchain/run.sh)"
		export LD64
	fi
	bound() { perl -e 'alarm 60; exec @ARGV' -- "$@"; }
	B=$FEX_OUT/build
	[ -f "$B/FEXCore/Source/libFEXCore.a" ] || fail "no FEX build in $FEX_OUT (set FEX_OUT, or run $FEX_DIR/run.sh)"
	# fex_host links the FEXCore libraries of $B read-only, the way x86_64_cli_corpus.sh does.
	FLAGS=$(ninja -C "$B" -t commands FEXCore | grep 'Interface/Core/Core.cpp$' | sed -e 's|^[^ ]* ||' -e 's| -MD .*||' || true)
	[ -n "$FLAGS" ] || fail "cannot read the FEXCore compile flags from $B"
	LIBS=$(find "$B" -name '*.a' ! -name libJemallocLibs.a | sort | tr '\n' ' ')
	mkdir -p "$T/host"
	for f in macho_map gmem binder; do
		clang -arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-builtin -fno-stack-protector -ffreestanding \
		    -I"$MLDR" -I"$REPO/src/startup/mldr" -c "$MLDR/$f.c" -o "$T/host/$f.o"
	done
	clang -arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -I"$MLDR" -c "$MLDR/guest_sys.c" -o "$T/host/guest_sys.o"
	# shellcheck disable=SC2086
	eval c++ "$FLAGS" -I'"$FEX_DIR"' -I'"$MLDR"' -Wno-unused-parameter -fno-color-diagnostics -o '"$T/host/fex_host"' \
	    '"$FEX_DIR/fex_host.cpp"' '"$T/host/macho_map.o"' '"$T/host/gmem.o"' '"$T/host/binder.o"' '"$T/host/guest_sys.o"' $LIBS \
	    2>"$T/host.build" || { tail -20 "$T/host.build"; exit 2; }
	codesign -s - -f "$T/host/fex_host" 2>/dev/null
	mkdir -p "$T/tbd"
	"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$T/lib" "$GUEST" >"$T/lib.build" 2>&1 || { tail -20 "$T/lib.build"; exit 2; }
	cp "$LIBSYS_DIR/libSystem_$GUEST.tbd" "$T/tbd/libSystem.tbd"
fi

if [ "$SMOKE" != 1 ] && [ "$GUEST" = native ]; then
	OUT=$T/out
	. "$VHERE/../mach_common.sh"
	PREBUILT_DYLD_DIR=${PREBUILT_DYLD_DIR:-${DYLD_OUT:-$REPO/build-macos/dyld/out}}
	[ -x "$PREBUILT_DYLD_DIR/dyld" ] || fail "no prebuilt dyld in $PREBUILT_DYLD_DIR (set PREBUILT_DYLD_DIR); this script does not build one"
	mach_build
	DYLD_DIR=$REPO/src/startup/mldr/macos/dyld-port
	TL=$T/launch.d
	mkdir -p "$TL"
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
	local gf=(-arch arm64 -O2 -ffreestanding -fno-builtin -nostdlibinc) lf # arch-lint: guest
	if [ "$GUEST" = i386 ]; then # ld64 links it against the dylib itself, so a mutated libSystem needs no relink
		local i386=(-target i386-apple-macos10.6 -O2 -ffreestanding -fno-builtin -nostdlibinc -fPIC -Wall -Wextra -Werror -fno-stack-protector
		    -I"$LIBSYS_DIR/libc/include" -I"$QT_SRC")
		clang "${i386[@]}" -c "$1" -o "$T/movdump.o"
		clang "${i386[@]}" -c "${QTFILE:-$QT_SRC/qt_mov_probe.c}" -o "$T/qt_mov_probe.o"
		"$LD64" -arch i386 -macosx_version_min 10.6 -e _main -bind_at_load -headerpad 0x1000 -o "$R/app/$2" \
		    "$T/movdump.o" "$T/qt_mov_probe.o" "$T/lib/libSystem.B.dylib" "$(clang -print-libgcc-file-name)" # 64-bit division from compiler-rt
		return
	fi
	if [ "$GUEST" = x86_64 ]; then
		gf=(-target x86_64-apple-macos10.12 -O2 -ffreestanding -fno-builtin -nostdlibinc -fPIC)
		lf=(-Wl,-bind_at_load -L"$T/tbd")
	else
		lf=(-L"$MD/tbd")
	fi
	clang "${gf[@]}" -I"$LIBSYS_DIR/libc/include" \
	    -Wall -Wextra -Werror -fno-stack-protector -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains \
	    "${lf[@]}" -lSystem -I"$QT_SRC" "$1" "${QTFILE:-$QT_SRC/qt_mov_probe.c}" -o "$R/app/$2"
	codesign -s - -f "$R/app/$2" 2>/dev/null
}

# The host seam: the arm64 guest runs natively and the x86_64 and i386 guests under FEX, all only on an arm64 host.
run_movdump() { # mode clip
	if [ "$GUEST" != native ]; then
		require_host_arch arm64 "$GUEST guests run on FEX, arm64 hosts only"
		bound "$T/host/fex_host" --mode "$GUEST" --libsystem "${XLIB:-$T/lib/libSystem.B.dylib}" "$R/app/$MOVDUMP" "$1" "$2"
		return
	fi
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

# o: clip n with its stco rewritten as co64, every offset 4 GiB further: the samples lie outside the file.
patch_co64() { # SRC DST: moov is the last box, so growing it leaves the media data where it was
	python3 -I - "$@" <<'PY'
import struct, sys
b = bytearray(open(sys.argv[1], "rb").read())

def one(start, end, tag):
    i, found = start, []
    while i < end:
        size, t = struct.unpack(">I4s", b[i:i + 8])
        assert size >= 8 and i + size <= end
        if t == tag:
            found.append((i, i + size))
        i += size
    assert len(found) == 1, tag
    return found[0]

moov = one(0, len(b), b"moov")
assert moov[1] == len(b)
chain = [moov]
for tag in (b"trak", b"mdia", b"minf", b"stbl"):
    chain.append(one(chain[-1][0] + 8, chain[-1][1], tag))
s, e = one(chain[-1][0] + 8, chain[-1][1], b"stco")
n = struct.unpack(">I", b[s + 12:s + 16])[0]
assert e == s + 16 + 4 * n
offs = struct.unpack(">%dI" % n, b[s + 16:e])
new = struct.pack(">I4sII", 16 + 8 * n, b"co64", 0, n) + b"".join(struct.pack(">Q", o + (1 << 32)) for o in offs)
for start, end in chain:
    struct.pack_into(">I", b, start, end - start + len(new) - (e - s))
open(sys.argv[2], "wb").write(bytes(b[:s]) + new + bytes(b[e:]))
PY
}
patch_co64 "$R/data/n.mov" "$R/data/o.mov"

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
			head -4 "$T/$c.$mode.diff" >&2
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
check_wide_offsets() { neg_check o "sample outside the file"; }
# check_map: the guest's mmap of a clip shows the clip's own first page (movdump head prints its FNV-1a); 0 equal, 1 differs, 2 failed
check_map() {
	local want got
	want=$(python3 -I -c 'import sys; h = 0xcbf29ce484222325
for b in open(sys.argv[1], "rb").read(4096):
    h = (h ^ b) * 0x100000001b3 & (1 << 64) - 1
print("%016x" % h)' "$R/data/a.mov") || return 2
	got=$(run_movdump head "$R/data/a.mov" 2>"$GUEST_ERR") || { cat "$GUEST_ERR" >&2; return 2; }
	[ "$got" = "$want" ] || { echo "head hash $got, file $want" >&2; return 1; }
}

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
for check in check_A check_B check_rate check_media_time check_wide_offsets check_map; do
	rc=0
	$check || rc=$?
	[ $rc = 0 ] || fail "$check failed (rc $rc)"
done
echo "diff A ok, diff B ok, negative checks ok, mapping ok (clips $CLIPS, guest movdump)"

mutate() { # name file check sed-expr...: the check must report 1
	local name=$1 file=$2 check=$3 src=$T/mut.$2 rc=0 orig=$VHERE/$2
	[ "$file" = "libsystem_$GUEST.s" ] && orig=$LIBSYS_DIR/$file
	[ "$file" = qt_mov_probe.c ] && orig=$QT_SRC/$file
	shift 3
	cp "$orig" "$src"
	for e in "$@"; do sed -i.bak "$e" "$src"; done
	rm -f "$src.bak"
	cmp -s "$orig" "$src" && fail "mutation $name did not change $file"
	local saved_v=$VIDREF saved_m=$MOVDUMP
	case $file in
	vidref.m) VIDREF=$T/vidref.mut; build_vidref "$src" "$VIDREF" ;;
	movdump.c) MOVDUMP=movdump.mut; build_movdump "$src" "$MOVDUMP" ;;
	qt_mov_probe.c) MOVDUMP=movdump.mut; QTFILE=$src; build_movdump "$VHERE/movdump.c" "$MOVDUMP" ;;
	libsystem_*.s)
		rm -rf "$T/libsrc"; cp -R "$LIBSYS_DIR" "$T/libsrc"; cp "$src" "$T/libsrc/$file"
		"$T/libsrc/build.sh" "$T/libsrc" "$T/lib.mut" "$GUEST" >"$T/lib.mut.build" 2>&1 || { tail -20 "$T/lib.mut.build"; fail "mutation $name did not build"; }
		XLIB=$T/lib.mut/libSystem.B.dylib ;;
	esac
	$check 2>"$T/mut.log" || rc=$?
	VIDREF=$saved_v MOVDUMP=$saved_m XLIB= QTFILE=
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

mutate probe-offset-cut-to-32-bits qt_mov_probe.c check_wide_offsets \
    's/uint64_t offset = wide ? read_be64(/uint64_t offset = wide ? (uint32_t)read_be64(/'
# Only the emulated layer can break this one: the guest source and the host are unchanged. The stub maps from file offset 4096.
case $GUEST in
x86_64) mutate fex-mmap-offset-page-shifted libsystem_x86_64.s check_map 's/^STUB mmap, 197.*/STUBC mmap, 197, %r9d, 4096/' ;;
i386) mutate fex-mmap-offset-page-shifted libsystem_i386.s check_map \
    's/^STUB mmap, 197.*/.globl _mmap; .p2align 4; _mmap: movl $4096, 24(%esp); movl $197, %eax; int $0x80; jc Lseterr; ret/' ;;
esac

echo "v0 OK ($GUEST)"
