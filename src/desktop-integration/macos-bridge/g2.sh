#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# G2: input events from the host reach a guest over the dmfb ring. The bridge replays an --events script in lockstep,
# the reactive guest redraws after each event, check_g2.py compares exact pixels. No window is ever shown.
# Usage: g2.sh [arm64|x86_64|all] (default all). Fresh run dir under <repo>/build-macos/gui; nothing is deleted.
# The build and FEX steps follow g1.sh; they are copied, not shared, because only about 25 lines repeat.
set -euo pipefail
MODE="${1:-all}"
case "$MODE" in arm64 | x86_64 | all) ;; *) echo "usage: g2.sh [arm64|x86_64|all]"; exit 2 ;; esac
export LC_ALL=C
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../.." && pwd)"
BUILD="$ROOT/build-macos/gui"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
SDK="$(xcrun --show-sdk-path)"
LIBSYS_DIR="$ROOT/src/startup/mldr/macos/libsystem"
FEX_RUN="$ROOT/src/startup/mldr/emu/fex/macos/run.sh"
FEX_OUT="$ROOT/build-macos/fex"
mkdir -p "$BUILD"
RUN="$(mktemp -d "$BUILD/g2.XXXXXX")"
NSHM=0
TMO=20 # bridge timeout in seconds; mutation probes lower it
FW=(-framework AppKit -framework QuartzCore -framework ImageIO -framework CoreGraphics)
CHK="$HERE/check_g2.py"

# The scripts: lockstep scene (ends with a held button so the crosshair stays visible), a hostile tail, an overflow.
printf '%s\n' 'move 40 30' 'down 0 41 31' 'drag 0 90 70' 'up 0 90 70' 'key down 11 0' 'key up 11 0' 'text DARLING G2' 'scroll 3 -2' \
	'move 12 185' 'move 250 3' 'down 2 150 60' 'close' > "$RUN/scene.ev"
printf '%s\n' 'move 10 10' 'move 20 20' 'close' > "$RUN/badtail.ev"
printf '%s\n' 'burst 100' 'close' > "$RUN/burst.ev"
printf '%s\n' 'move 300 10' 'down 0 -7 500' 'move 128 96' 'close' > "$RUN/clamp.ev" # outside the frame: clamped, never a rejected frame

build_guest() { # SRC OUT: the arm64 guest, freestanding, raw syscalls
	clang -arch arm64 -O1 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector -nostdlib -Wl,-e,_main \
		-L"$SDK/usr/lib" -lSystem "$1/g2_guest.c" -o "$2/g2_guest" && codesign -s - -f "$2/g2_guest" 2> /dev/null
}
build_x86() { # SRC OUT: the x86_64 guest on the private libSystem stubs in $LIBSYS
	clang -arch x86_64 -O1 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -nostdlib -Wl,-e,_main \
		-Wl,-no_fixup_chains -Wl,-bind_at_load -L"$LIBSYS/tbd" -lSystem "$1/g2_guest.c" -o "$2/g2_x86" && codesign -s - -f "$2/g2_x86" 2> /dev/null
}
build_bridge() { clang -arch arm64 -O1 -Wall -Wextra -Werror -fobjc-arc "${FW[@]}" "$1/bridge.m" -o "$2" && codesign -s - -f "$2" 2> /dev/null; }

# fn_stlr BIN: dmg_next_event() has a release store (stlr); a proxy, it does not prove the target is the ring tail
fn_stlr() { local t; t="$(otool -tv "$1" | awk '/^_dmg_next_event:/{p=1; next} /^_[A-Za-z0-9_]+:$/{p=0} p')"; [ -n "$t" ] && grep -qw stlr <<< "$t"; }

# run_bridge OUT BRIDGE SCRIPT MODE GUEST...: spawn the guest under the bridge with the script; stderr goes to OUT/err
run_bridge() {
	local o="$1" br="$2" ev="$3" mode="$4"; shift 4
	NSHM=$((NSHM + 1)); rc=0
	perl -e 'alarm 120; exec @ARGV' "$br" --shm "$o/s$NSHM.shm" --events "$ev" --timeout "$TMO" --render-to "$o/g2.png" --dump-bgra "$o/g2.raw" -- "$@" '{shm}' ${mode:+"$mode"} 2> "$o/err" || rc=$?
}

# scene OUT GUEST...: lockstep script, rc 0, exact counts, raw and PNG equal the golden
scene() {
	local o="$1"; shift
	local n; n="$(python3 -I "$CHK" count "$RUN/scene.ev")"
	run_bridge "$o" "$BRIDGE" "$RUN/scene.ev" "" "$@"
	[ "$rc" = 0 ] || { echo "bridge rc=$rc: $(head -c 300 "$o/err")"; return 1; }
	grep -qF "dmac-bridge: $((n + 1)) accepted, 0 rejected" "$o/err" || { echo "unexpected frame counts: $(cat "$o/err")"; return 1; }
	grep -qF "dmac-bridge: events: $((n + 1)) delivered, 0 dropped" "$o/err" || { echo "unexpected event counts: $(cat "$o/err")"; return 1; }
	python3 -I "$CHK" raw "$o/g2.raw" "$RUN/scene.ev" || return 1
	python3 -I "$CHK" png "$o/g2.png" "$RUN/scene.ev" || return 1
}

# badtail OUT GUEST...: the guest writes an impossible tail; the bridge refuses the next push (rc 3) and keeps the frame
badtail() {
	local o="$1"; shift
	run_bridge "$o" "$BRIDGE" "$RUN/badtail.ev" badtail "$@"
	[ "$rc" = 3 ] || { echo "badtail: rc=$rc (want 3): $(head -c 300 "$o/err")"; return 1; }
	grep -qF "REJECT: ring tail invalid" "$o/err" || { echo "badtail: no 'REJECT: ring tail invalid': $(head -c 300 "$o/err")"; return 1; }
	grep -qF "dmac-bridge: 2 accepted, 1 rejected" "$o/err" && grep -qF "events: 1 delivered, 0 dropped" "$o/err" || { echo "badtail: wrong counts: $(tail -2 "$o/err")"; return 1; }
	printf '%s\n' 'move 10 10' > "$o/one.ev"
	python3 -I "$CHK" raw "$o/g2.raw" "$o/one.ev" > /dev/null || { echo "badtail: the frame after event 1 was not kept"; return 1; }
}

# overflow OUT GUEST...: 100 events while the guest sleeps: 64 fit, 36 drop, the guest drew exactly the 64
overflow() {
	local o="$1"; shift
	run_bridge "$o" "$BRIDGE" "$RUN/burst.ev" slow "$@"
	[ "$rc" = 0 ] || { echo "overflow: rc=$rc: $(head -c 300 "$o/err")"; return 1; }
	grep -qF "events: 65 delivered, 36 dropped" "$o/err" || { echo "overflow: wrong counts: $(tail -2 "$o/err")"; return 1; }
	python3 -I "$CHK" raw "$o/g2.raw" "$RUN/burst.ev" > /dev/null || { echo "overflow: the guest did not draw exactly 64 events"; return 1; }
}

echo "===== G2 input (dmfb ring, offscreen)"
# clamp OUT GUEST...: pointer events outside the frame are clamped by the bridge, so no frame is rejected
clamp() {
	local o="$1"; shift
	run_bridge "$o" "$BRIDGE" "$RUN/clamp.ev" "" "$@"
	[ "$rc" = 0 ] && grep -qF "dmac-bridge: 4 accepted, 0 rejected" "$o/err" || { echo "clamp: rc=$rc: $(head -c 300 "$o/err")"; return 1; }
	python3 -I "$CHK" raw "$o/g2.raw" "$RUN/clamp.ev" > /dev/null || { echo "clamp: wrong picture"; return 1; }
}

echo "== build, golden self-test and host tests"
build_bridge "$HERE" "$RUN/bridge" || { echo "FAIL: bridge build"; exit 2; }
BRIDGE="$RUN/bridge"
python3 -I "$CHK" selftest || { echo "FAIL: selftest"; exit 4; }
clang -O1 -Wall -Wextra -Werror "$HERE/layout_test.c" -o "$RUN/layout_test" && "$RUN/layout_test" || { echo "FAIL: layout"; exit 4; }
clang -O1 -Wall -Wextra -Werror "$HERE/ring_test.c" -o "$RUN/ring_test" -lpthread && "$RUN/ring_test" || { echo "FAIL: ring_test"; exit 4; }
clang -O1 -g -fsanitize=thread -Wall -Wextra -Werror "$HERE/ring_test.c" -o "$RUN/ring_test_tsan" -lpthread && "$RUN/ring_test_tsan" || { echo "FAIL: ring_test under TSan"; exit 4; }
clang -arch arm64 -O1 -Wall -Wextra -Werror -fobjc-arc -framework AppKit -framework CoreGraphics "$HERE/input_test.m" -o "$RUN/input_test" && "$RUN/input_test" || { echo "FAIL: input_test"; exit 4; }

if [ "$MODE" != x86_64 ]; then
	build_guest "$HERE" "$RUN" || { echo "FAIL: guest build"; exit 2; }
	echo "== arm64 guest is raw syscalls only, dmg_next_event releases the tail"
	[ -z "$(nm -u "$RUN/g2_guest" | grep -v ':$' || true)" ] || { echo "FAIL: guest imports symbols"; exit 5; }
	fn_stlr "$RUN/g2_guest" || { echo "FAIL: no release store in dmg_next_event()"; exit 5; }
	echo "== arm64 scene: lockstep events, dirty rects, exact pixels"
	scene "$RUN" "$RUN/g2_guest" || { echo "FAIL: arm64 scene"; exit 4; }
	cp "$RUN/g2.raw" "$RUN/arm64.raw"
	echo "== out-of-frame pointer coordinates are clamped"
	clamp "$RUN" "$RUN/g2_guest" || { echo "FAIL: arm64 clamp"; exit 4; }
	echo "== hostile tail and ring overflow"
	badtail "$RUN" "$RUN/g2_guest" || { echo "FAIL: arm64 badtail"; exit 4; }
	overflow "$RUN" "$RUN/g2_guest" || { echo "FAIL: arm64 overflow"; exit 4; }
	echo "  ok: badtail rejected with frames kept, 64 delivered and 36 dropped"
fi

if [ "$MODE" != arm64 ]; then
	echo "== x86_64 guest under FEX on the private libSystem (no Rosetta)"
	mkdir -p /tmp/agent-locks
	lockf -t 1200 /tmp/agent-locks/darling-fex-build.lock env BUILD_ONLY=1 OUT="$FEX_OUT" bash "$FEX_RUN" > "$RUN/fex.log" 2>&1 || { tail -20 "$RUN/fex.log"; echo "FAIL: cannot build the FEX harness"; exit 1; }
	FEXHOST="$FEX_OUT/fex_host"
	LIBSYS="$RUN/libsys"; mkdir -p "$LIBSYS/tbd"
	"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$LIBSYS" x86_64 > "$LIBSYS/build.log" 2>&1 || { cat "$LIBSYS/build.log"; echo "FAIL: libSystem build"; exit 1; }
	cp "$LIBSYS_DIR/libSystem_x86_64.tbd" "$LIBSYS/tbd/libSystem.tbd"
	build_x86 "$HERE" "$RUN" || { echo "FAIL: x86_64 guest build"; exit 2; }
	[ "$(lipo -archs "$RUN/g2_x86")" = x86_64 ] || { echo "FAIL: guest is not x86_64"; exit 5; }
	[ "$(nm -u "$RUN/g2_x86" | grep -v ':$' | sed 's/^ *//' | sort | tr '\n' ' ')" = "_exit _mmap _munmap _nanosleep _open _write " ] || { echo "FAIL: unexpected imports"; nm -u "$RUN/g2_x86"; exit 5; }
	XG=("$FEXHOST" --libsystem "$LIBSYS/libSystem.B.dylib" "$RUN/g2_x86")
	scene "$RUN" "${XG[@]}" || { echo "FAIL: x86_64 scene"; exit 4; }
	grep -q '^fex_host: host arch=arm64 rosetta_translated=0$' "$RUN/err" || { echo "FAIL: not native arm64 FEX"; exit 4; }
	cp "$RUN/g2.raw" "$RUN/x86_64.raw"
	badtail "$RUN" "${XG[@]}" || { echo "FAIL: x86_64 badtail"; exit 4; }
	clamp "$RUN" "${XG[@]}" || { echo "FAIL: x86_64 clamp"; exit 4; }
	overflow "$RUN" "${XG[@]}" || { echo "FAIL: x86_64 overflow"; exit 4; }
	echo "  ok: x86_64 scene, badtail and overflow"
	if [ "$MODE" = all ]; then
		cmp "$RUN/arm64.raw" "$RUN/x86_64.raw" || { echo "FAIL: arm64 and x86_64 frames differ"; exit 4; }
		echo "  ok: the arm64 and x86_64 raw frames are byte-identical"
		cp "$RUN/x86_64.raw" "$RUN/flip.raw"
		printf '\001' | dd of="$RUN/flip.raw" bs=1 seek=1000 conv=notrunc 2> /dev/null
		if cmp -s "$RUN/arm64.raw" "$RUN/flip.raw"; then echo "FAIL: cmp missed a one-byte difference"; exit 4; fi
		echo "  ok: a one-byte edit of the x86_64 frame makes cmp fail"
	fi
fi

echo "== mutation probes: each edited copy must fail its check"
survived=0
TMO=6
verdict() { # NAME RC: a probe passes when the check failed
	if [ "$2" = 0 ]; then echo "  SURVIVED: $1"; survived=$((survived + 1)); else echo "  killed: $1"; fi
}
if [ "$MODE" != x86_64 ]; then
	# mut NAME FILE OLD NEW: a guest-side edit in a scratch copy, the original bridge is reused
	mut() {
		local d="$RUN/mut/$1"
		python3 -I "$HERE/mutate.py" "$HERE" "$d" "$2" "$3" "$4" || { echo "FAIL: mutation $1 did not apply"; exit 2; }
		build_guest "$d" "$d" || { echo "FAIL: mutation $1 does not build"; exit 2; }
		scene "$d" "$d/g2_guest" > "$d/out" 2>&1 && verdict "$1" 0 || verdict "$1" 1
	}
	# bmut NAME FILE OLD NEW CASE: a bridge-side edit; CASE is scene, badtail or overflow, the guest is the original
	bmut() {
		local d="$RUN/mut/$1"
		python3 -I "$HERE/mutate.py" "$HERE" "$d" "$2" "$3" "$4" || { echo "FAIL: mutation $1 did not apply"; exit 2; }
		build_bridge "$d" "$d/bridge" || { echo "FAIL: mutation $1 does not build"; exit 2; }
		BRIDGE="$d/bridge"
		"$5" "$d" "$RUN/g2_guest" > "$d/out" 2>&1 && verdict "$1" 0 || verdict "$1" 1
		BRIDGE="$RUN/bridge"
	}
	# every drawing call of the guest removed in turn
	while IFS= read -r n; do
		d="$RUN/mut/del$n"; mkdir -p "$d"
		for f in "$HERE"/*.[chm]; do cp "$f" "$d/"; done
		sed "${n}d" "$HERE/g2_guest.c" > "$d/g2_guest.c"
		build_guest "$d" "$d" || { echo "FAIL: deleting line $n does not build"; exit 2; }
		scene "$d" "$d/g2_guest" > "$d/out" 2>&1 && verdict "delete g2_guest.c:$n" 0 || verdict "delete g2_guest.c:$n" 1
	done < <(grep -n -E '^	(dm_(clear|rect|line)\(|dm_text\(&F)' "$HERE/g2_guest.c" | grep -v 'old\.x' | cut -d: -f1)
	mut erase-old-crosshair g2_guest.c 'dm_rect(&F, (int32_t)old.x, (int32_t)old.y, (int32_t)old.w, (int32_t)old.h, BG);' '(void)old;'
	mut dirty-without-old-crosshair g2_guest.c 'H->dirty[0] = old;' 'H->dirty[0] = cross_box();'
	mut guest-ignores-text g2_guest.c 'if (e->type == DMFB_EV_TEXT && ntyped < 40) {' 'if (0) {'
	mut guest-ignores-button-up g2_guest.c 'buttons &= ~(1u << e->code);' '(void)0;'
	python3 -I "$HERE/mutate.py" "$HERE" "$RUN/mut/plain" dmfb.h '__atomic_store_n(&h->ring_tail, tail + 1, __ATOMIC_RELEASE);' 'h->ring_tail = tail + 1;' && build_guest "$RUN/mut/plain" "$RUN/mut/plain" || { echo "FAIL: plain-store mutation"; exit 2; }
	fn_stlr "$RUN/mut/plain/g2_guest" && verdict plain-tail-store 0 || verdict plain-tail-store 1
	bmut bridge-no-head-release dmfb.h '__atomic_store_n(&h->ring_head, ++tx->head, __ATOMIC_RELEASE);' '++tx->head;' scene
	bmut bridge-no-script-clamp bridge.m 'x = x < 0 ? 0 : x >= (int32_t)sc->fw ? (int32_t)sc->fw - 1 : x;' '(void)0;' clamp
	bmut bridge-no-tail-check dmfb.h 'if (tx->head - tail > DMFB_RING_CAPACITY) return -1;' '' badtail
	bmut bridge-ring-holds-32 dmfb.h 'if (tx->head - tail == DMFB_RING_CAPACITY) {' 'if (tx->head - tail == 32) {' overflow
	bmut bridge-wrong-slot dmfb.h 'h->ring[tx->head % DMFB_RING_CAPACITY] = *e;' 'h->ring[(tx->head + 1) % DMFB_RING_CAPACITY] = *e;' scene
	bmut bridge-no-drop-count dmfb.h '++tx->dropped, __ATOMIC_RELAXED' 'tx->dropped, __ATOMIC_RELAXED' overflow
fi

if [ "$MODE" != arm64 ]; then
	# xbmut NAME FILE OLD NEW: a bridge-side edit, the guest is the original x86_64 one under FEX
	xbmut() {
		local d="$RUN/mut/$1"
		python3 -I "$HERE/mutate.py" "$HERE" "$d" "$2" "$3" "$4" || { echo "FAIL: mutation $1 did not apply"; exit 2; }
		build_bridge "$d" "$d/bridge" || { echo "FAIL: mutation $1 does not build"; exit 2; }
		BRIDGE="$d/bridge"
		scene "$d" "${XG[@]}" > "$d/out" 2>&1 && verdict "$1" 0 || verdict "$1" 1
		BRIDGE="$RUN/bridge"
	}
	xbmut x86-bridge-wrong-slot dmfb.h 'h->ring[tx->head % DMFB_RING_CAPACITY] = *e;' 'h->ring[(tx->head + 1) % DMFB_RING_CAPACITY] = *e;'
	xbmut x86-bridge-no-head-release dmfb.h '__atomic_store_n(&h->ring_head, ++tx->head, __ATOMIC_RELEASE);' '++tx->head;'
fi
[ "$survived" = 0 ] || { echo "FAIL: $survived mutation(s) survived"; exit 4; }
echo "g2 OK"
