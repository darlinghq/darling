#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# G2b: frame resize and backing scale on dmfb (offscreen proof, zero lldb).
# Usage: g2b.sh [arm64|x86_64|all] (default all). Fresh run dir under <repo>/build-macos/gui.
set -euo pipefail
MODE="${1:-all}"
case "$MODE" in arm64 | x86_64 | all) ;; *) echo "usage: g2b.sh [arm64|x86_64|all]"; exit 2 ;; esac
export LC_ALL=C
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../.." && pwd)"
BUILD="$ROOT/build-macos/gui"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
SDK="$(xcrun --show-sdk-path)"
LIBSYS_DIR="$ROOT/src/startup/mldr/macos/libsystem"
FEX_RUN="$ROOT/src/startup/mldr/emu/fex/macos/run.sh"
FEX_OUT="${FEX_OUT:-$ROOT/build-macos/fex}"
mkdir -p "$BUILD"
RUN="$(mktemp -d "$BUILD/g2b.XXXXXX")"
NSHM=0
TMO=20
FW=(-framework AppKit -framework QuartzCore -framework ImageIO -framework CoreGraphics)
CHK="$HERE/check_g2b.py"

printf '%s\n' 'snap s0' 'move 300 200' 'snap s0c' 'resize 320 240 200' 'move 300 200' 'snap s1' \
	'resize 240 180 150' 'text HI150' 'snap s2' 'resize 240 180 200' 'snap s2s' 'resize 160 120 100' 'move 300 200' 'snap s3' 'close' > "$RUN/scene.ev"
printf '%s\n' 'resize 320 240 200' 'close' > "$RUN/hostile.ev"

build_guest() {
	clang -arch arm64 -O1 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector -nostdlib -Wl,-e,_main \
		-L"$SDK/usr/lib" -lSystem "$1/g2b_guest.c" -o "$2/g2b_guest" && codesign -s - -f "$2/g2b_guest" 2> /dev/null
}
build_x86() {
	clang -arch x86_64 -O1 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -nostdlib -Wl,-e,_main \
		-Wl,-no_fixup_chains -Wl,-bind_at_load -L"$LIBSYS/tbd" -lSystem "$1/g2b_guest.c" -o "$2/g2b_x86" && codesign -s - -f "$2/g2b_x86" 2> /dev/null
}
build_bridge() { clang -arch arm64 -O1 -Wall -Wextra -Werror -fobjc-arc "${FW[@]}" "$1/bridge.m" -o "$2" && codesign -s - -f "$2" 2> /dev/null; }
has_stlr() { local t; t="$(otool -tv "$1" | awk -v fn="_$2:" '$0 == fn{p=1; next} /^_[A-Za-z0-9_]+:$/{p=0} p')"; [ -n "$t" ] && grep -qw stlr <<< "$t"; }

scene() {
	local o="$1" snap="$1/snaps"; shift
	mkdir -p "$snap"
	NSHM=$((NSHM + 1)); rc=0
	perl -e 'alarm 120; exec @ARGV' "$BRIDGE" --shm "$o/s$NSHM.shm" --size 256x192 --max-size 320x240 --scale 150 \
		--snap-dir "$snap" --events "$RUN/scene.ev" --timeout "$TMO" -- "$@" '{shm}' 2> "$o/err" || rc=$?
	[ "$rc" = 0 ] || { echo "bridge rc=$rc: $(head -c 300 "$o/err")"; return 1; }
	python3 -I "$CHK" verify "$snap" "$RUN/scene.ev" 256 192 150 || return 1
}

neg_guest() {
	local o="$1" mode="$2" want_msg="$3"; shift 3
	mkdir -p "$o"
	NSHM=$((NSHM + 1)); rc=0
	perl -e 'alarm 120; exec @ARGV' "$BRIDGE" --shm "$o/s$NSHM.shm" --size 256x192 --max-size 320x240 --scale 100 \
		--events "$RUN/hostile.ev" --timeout "$TMO" --dump-bgra "$o/neg.raw" -- "$@" '{shm}' "$mode" 2> "$o/err" || rc=$?
	[ "$rc" = 3 ] || { echo "$mode: rc=$rc (want 3): $(cat "$o/err")"; return 1; }
	grep -qF "$want_msg" "$o/err" || { echo "$mode: missing '$want_msg': $(cat "$o/err")"; return 1; }
	grep -qF "dmac-bridge: 1 accepted, 1 rejected" "$o/err" || { echo "$mode: wrong counts: $(tail -2 "$o/err")"; return 1; }
	[ "$(wc -c < "$o/neg.raw" | tr -d ' ')" = 196608 ] || { echo "$mode: previous frame size lost"; return 1; }
}

cli_neg() {
	local tag="$1"; shift
	NSHM=$((NSHM + 1)); rc=0
	"$BRIDGE" --shm "$RUN/neg-$tag.shm" "$@" -- /usr/bin/true '{shm}' 2> "$RUN/neg-$tag.err" || rc=$?
	[ "$rc" = 2 ] || { echo "cli negative $tag returned $rc (want 2)"; exit 4; }
}

echo "===== G2b resize and backing scale (dmfb v1, offscreen)"
build_bridge "$HERE" "$RUN/bridge" || { echo "FAIL: bridge build"; exit 2; }
BRIDGE="$RUN/bridge"
python3 -I "$CHK" selftest || { echo "FAIL: golden selftest"; exit 4; }
clang -O1 -Wall -Wextra -Werror "$HERE/layout_test.c" -o "$RUN/layout_test" && "$RUN/layout_test" || { echo "FAIL: layout"; exit 4; }
clang -arch arm64 -O1 -Wall -Wextra -Werror -fobjc-arc -framework AppKit -framework CoreGraphics "$HERE/input_test.m" -o "$RUN/input_test" && "$RUN/input_test" || { echo "FAIL: input_test"; exit 4; }

echo "== CLI and script validation negatives"
cli_neg size_gt_max --size 256x192 --max-size 128x96 --dump-bgra "$RUN/x.raw"
cli_neg scale_low --scale 25 --dump-bgra "$RUN/x.raw"
cli_neg scale_high --scale 500 --dump-bgra "$RUN/x.raw"
cli_neg size_neg_wrap --size -4294967040x192 --dump-bgra "$RUN/x.raw"
cli_neg size_junk --size 256x192junk --dump-bgra "$RUN/x.raw"
cli_neg scale_neg_wrap --scale -4294967196 --dump-bgra "$RUN/x.raw"
cli_neg scale_junk --scale 100px --dump-bgra "$RUN/x.raw"
cli_neg snap_empty --snap-dir "" --dump-bgra "$RUN/x.raw"
printf '%s\n' 'resize 400 200 100' 'close' > "$RUN/bad_resize.ev"
cli_neg bad_resize --size 256x192 --max-size 320x240 --snap-dir "$RUN" --events "$RUN/bad_resize.ev"
printf '%s\n' 'resize -4294967040 192 100' 'close' > "$RUN/bad_resize_neg.ev"
cli_neg bad_resize_neg --size 256x192 --max-size 320x240 --snap-dir "$RUN" --events "$RUN/bad_resize_neg.ev"
printf '%s\n' 'snap ../bad' 'close' > "$RUN/bad_snap.ev"
cli_neg bad_snap --size 256x192 --snap-dir "$RUN" --events "$RUN/bad_snap.ev"
echo "  ok: CLI and script validation negatives exited 2"

if [ "$MODE" != x86_64 ]; then
	build_guest "$HERE" "$RUN" || { echo "FAIL: guest build"; exit 2; }
	[ -z "$(nm -u "$RUN/g2b_guest" | grep -v ':$' || true)" ] || { echo "FAIL: guest imports symbols"; exit 5; }
	has_stlr "$RUN/g2b_guest" publish && has_stlr "$RUN/g2b_guest" dmg_next_event || { echo "FAIL: missing stlr"; exit 5; }
	mkdir -p "$RUN/arm64"
	scene "$RUN/arm64" "$RUN/g2b_guest" || { echo "FAIL: arm64 scene"; exit 4; }
	neg_guest "$RUN/arm64_ov" oversize "REJECT: width out of range" "$RUN/g2b_guest" || { echo "FAIL: arm64 oversize"; exit 4; }
	neg_guest "$RUN/arm64_bs" badscale "REJECT: backing scale out of range" "$RUN/g2b_guest" || { echo "FAIL: arm64 badscale"; exit 4; }
	echo "  ok: arm64 resize/scale scene and hostile negatives"
fi

if [ "$MODE" != arm64 ]; then
	echo "== x86_64 guest under FEX on private libSystem (no Rosetta)"
	mkdir -p /tmp/agent-locks
	lockf -t 1200 /tmp/agent-locks/darling-fex-build.lock env BUILD_ONLY=1 OUT="$FEX_OUT" bash "$FEX_RUN" > "$RUN/fex.log" 2>&1 || { tail -20 "$RUN/fex.log"; echo "FAIL: FEX build"; exit 1; }
	FEXHOST="$FEX_OUT/fex_host"
	LIBSYS="$RUN/libsys"; mkdir -p "$LIBSYS/tbd"
	"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$LIBSYS" x86_64 > "$LIBSYS/build.log" 2>&1 || { cat "$LIBSYS/build.log"; echo "FAIL: libSystem build"; exit 1; }
	cp "$LIBSYS_DIR/libSystem_x86_64.tbd" "$LIBSYS/tbd/libSystem.tbd"
	build_x86 "$HERE" "$RUN" || { echo "FAIL: x86_64 guest build"; exit 2; }
	[ "$(lipo -archs "$RUN/g2b_x86")" = x86_64 ] || { echo "FAIL: not x86_64"; exit 5; }
	[ "$(nm -u "$RUN/g2b_x86" | grep -v ':$' | sed 's/^ *//' | sort | tr '\n' ' ')" = "_exit _mmap _munmap _nanosleep _open _write " ] || { echo "FAIL: unexpected imports"; exit 5; }
	XG=("$FEXHOST" --libsystem "$LIBSYS/libSystem.B.dylib" "$RUN/g2b_x86")
	mkdir -p "$RUN/x86"
	scene "$RUN/x86" "${XG[@]}" || { echo "FAIL: x86_64 scene"; exit 4; }
	grep -q '^fex_host: host arch=arm64 rosetta_translated=0$' "$RUN/x86/err" || { echo "FAIL: not native arm64 FEX"; exit 4; }
	neg_guest "$RUN/x86_ov" oversize "REJECT: width out of range" "${XG[@]}" || { echo "FAIL: x86_64 oversize"; exit 4; }
	neg_guest "$RUN/x86_bs" badscale "REJECT: backing scale out of range" "${XG[@]}" || { echo "FAIL: x86_64 badscale"; exit 4; }
	echo "  ok: x86_64 resize/scale scene and hostile negatives"
	if [ "$MODE" = all ]; then
		for tag in s0 s0c s1 s2 s2s s3; do
			cmp "$RUN/arm64/snaps/$tag.raw" "$RUN/x86/snaps/$tag.raw" || { echo "FAIL: arm64 and x86_64 $tag.raw differ"; exit 4; }
		done
		cp "$RUN/x86/snaps/s1.raw" "$RUN/flip.raw"
		printf '\001' | dd of="$RUN/flip.raw" bs=1 seek=1000 conv=notrunc 2> /dev/null
		if cmp -s "$RUN/arm64/snaps/s1.raw" "$RUN/flip.raw"; then echo "FAIL: cmp missed edit"; exit 4; fi
		echo "  ok: all 6 arm64 and x86_64 raw snapshots are byte-identical"
	fi
fi

echo "== mutation probes: each edited copy must fail its check"
survived=0
verdict() { if [ "$2" = 0 ]; then echo "  SURVIVED: $1"; survived=$((survived + 1)); else echo "  killed: $1"; fi; }
bmut() {
	local d="$RUN/mut/$1" case_fn="$5"
	python3 -I "$HERE/mutate.py" "$HERE" "$d" "$2" "$3" "$4" || { echo "FAIL: mutation $1"; exit 2; }
	build_bridge "$d" "$d/bridge" || { echo "FAIL: mutation build $1"; exit 2; }
	BRIDGE="$d/bridge"
	"$case_fn" "$d" "${@:6}" > "$d/out" 2>&1 && verdict "$1" 0 || verdict "$1" 1
	BRIDGE="$RUN/bridge"
}
mut() {
	local d="$RUN/mut/$1"
	python3 -I "$HERE/mutate.py" "$HERE" "$d" "$2" "$3" "$4" || { echo "FAIL: mutation $1"; exit 2; }
	build_guest "$d" "$d" || { echo "FAIL: mutation build $1"; exit 2; }
	scene "$d" "$d/g2b_guest" > "$d/out" 2>&1 && verdict "$1" 0 || verdict "$1" 1
}

if [ "$MODE" != x86_64 ]; then
	bmut_badscale() { neg_guest "$1" badscale "REJECT: backing scale out of range" "$RUN/g2b_guest"; }
	bmut drop-scale-range dmfb.h 'else if (out->scale < DMFB_SCALE_MIN || out->scale > DMFB_SCALE_MAX) DMFB_FAIL("backing scale out of range");' '(void)0;' bmut_badscale
	bmut drop-resize-clamp-fw bridge.m 'sc->fw = rw;' '(void)rw;' scene "$RUN/g2b_guest"
	bmut drop-png-scale-ctm bridge.m 'CGContextScaleCTM(ctx, sc, sc);' '(void)sc;' scene "$RUN/g2b_guest"
	bmut drop-consume-scale bridge.m 'b->scale = s.scale;' '(void)s.scale;' scene "$RUN/g2b_guest"
	bmut drop-dirty-scale-copy bridge.m ' || s.scale != b->scale' '' scene "$RUN/g2b_guest"
	mut guest-ignores-resize g2b_guest.c 'if (e.type == DMFB_EV_RESIZE) {' 'if (0 && e.type == DMFB_EV_RESIZE) {'
	mut guest-drops-frame-scale dmfb_guest.h '*(volatile uint32_t *)&H->frame_scale = scale;' '(void)scale;'
fi
if [ "$MODE" != arm64 ]; then
	bmut x86-drop-resize-clamp-fw bridge.m 'sc->fw = rw;' '(void)rw;' scene "${XG[@]}"
fi
[ "$survived" = 0 ] || { echo "FAIL: $survived mutation(s) survived"; exit 4; }
echo "g2b OK"
