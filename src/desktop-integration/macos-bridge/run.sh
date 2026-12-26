#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# offscreen render check against an independent pattern, hostile writers (also under ASan), mutation probes.
# Each run uses a fresh directory under <repo>/build-macos/gui; nothing is ever deleted.
set -euo pipefail
export LC_ALL=C
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../.." && pwd)"
[ ! -x "$ROOT/tests/mldr/macos/check_licence_hygiene.sh" ] || "$ROOT/tests/mldr/macos/check_licence_hygiene.sh" --staged --repo "$ROOT"
BUILD="$ROOT/build-macos/gui"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
SDK="$(xcrun --show-sdk-path)"
mkdir -p "$BUILD"
RUN="$(mktemp -d "$BUILD/run.XXXXXX")"
NSHM=0
FW=(-framework AppKit -framework QuartzCore -framework ImageIO -framework CoreGraphics)

# build SRC OUT [asan]: bridge, writer and hostile writer from SRC into OUT
build() {
	local s="$1" o="$2"
	mkdir -p "$o"
	local san=()
	[ -n "${3:-}" ] && san=(-fsanitize=address -g)
	clang -arch arm64 -O1 -Wall -Wextra -Werror -fobjc-arc ${san[@]+"${san[@]}"} "${FW[@]}" "$s/bridge.m" -o "$o/bridge${3:+_asan}" || return 1
	[ -n "${3:-}" ] && { codesign -s - -f "$o/bridge_asan" 2> /dev/null || return 1; return 0; }
	local wf=(-arch arm64 -O1 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector -nostdlib -Wl,-e,_main -L"$SDK/usr/lib" -lSystem)
	clang "${wf[@]}" "$s/writer.c" -o "$o/writer" || return 1
	clang "${wf[@]}" -DDMW_HOSTILE "$s/writer.c" -o "$o/hostile" || return 1
	codesign -s - -f "$o/bridge" "$o/writer" "$o/hostile" 2> /dev/null
}

# bridge_run OUT BRIDGE_BIN ARGS...: under a watchdog, stderr in OUT/err, sets rc ({shm} is the per-run path)
bridge_run() {
	local o="$1" br="$2"; shift 2
	NSHM=$((NSHM + 1))
	rc=0
	perl -e 'alarm 60; exec @ARGV' "$o/$br" --shm "$o/s$NSHM.shm" "$@" 2> "$o/err" || rc=$?
}

# functional OUT: both variants, PNG and raw dump
functional() {
	local o="$1" v w h
	for v in "full 256 192" "small 128 96"; do
		set -- $v; w="$2"; h="$3"
		bridge_run "$o" bridge --render-to "$o/$1.png" --dump-bgra "$o/$1.raw" -- "$o/writer" '{shm}' $([ "$1" = small ] && echo small) || true
		[ "$rc" = 0 ] || { echo "$1: bridge rc=$rc: $(cat "$o/err")"; return 1; }
		grep -q '3 accepted, 0 rejected' "$o/err" || { echo "$1: unexpected counts: $(cat "$o/err")"; return 1; }
		python3 -I "$HERE/check.py" raw "$o/$1.raw" "$w" "$h" || return 1
		python3 -I "$HERE/check.py" png "$o/$1.png" "$w" "$h" || return 1
	done
}

# hostile OUT BRIDGE CASE WANT: rc 3, the reason on stderr, one good frame kept, no sanitizer report
hostile() {
	local o="$1" br="$2" c="$3" want="$4"
	MallocGuardEdges=1 MallocScribble=1 bridge_run "$o" "$br" --dump-bgra "$o/h.raw" -- "$o/hostile" '{shm}' "$c" || true
	[ "$rc" = 3 ] || { echo "$c: rc=$rc (want 3): $(head -c 400 "$o/err")"; return 1; }
	grep -qF "REJECT: $want" "$o/err" || { echo "$c: no 'REJECT: $want': $(head -c 400 "$o/err")"; return 1; }
	grep -q '1 accepted, 1 rejected' "$o/err" || { echo "$c: wrong counts: $(tail -1 "$o/err")"; return 1; }
	! grep -q 'AddressSanitizer' "$o/err" || { echo "$c: sanitizer report"; return 1; }
}

# seq_equal OUT: 5 accepted, 3 rejected, 5 again accepted (equal to the last accepted frame is not backwards)
seq_equal() {
	local o="$1"
	bridge_run "$o" bridge --dump-bgra "$o/h.raw" -- "$o/hostile" '{shm}' seq_equal || true
	[ "$rc" = 3 ] && grep -q '2 accepted, 1 rejected' "$o/err" || { echo "seq_equal: rc=$rc: $(tail -2 "$o/err")"; return 1; }
}

# flood OUT: 250 rejected frames print 8 + 2 REJECT lines (rate limit) and the summary keeps the exact total
flood() {
	local o="$1"
	bridge_run "$o" bridge --dump-bgra "$o/h.raw" -- "$o/hostile" '{shm}' reject_flood || true
	[ "$rc" = 3 ] && grep -q '1 accepted, 250 rejected' "$o/err" && [ "$(grep -c '^REJECT:' "$o/err")" = 10 ] || { echo "flood: rc=$rc: $(grep -c '^REJECT:' "$o/err") lines: $(tail -1 "$o/err")"; return 1; }
}

HOSTILE_CASES=(
	"version|header version mismatch" "magic|header magic changed" "cfg_map_bytes|header field map_bytes changed"
	"format|unsupported pixel format" "zero_w|width out of range" "huge_w|width out of range" "huge_h|height out of range"
	"stride_small|stride too small" "stride_unaligned|stride not a multiple of 4" "stride_overflow|frame exceeds mapping"
	"dirty_count|dirty rect count too large" "dirty_oob|dirty rect outside frame" "dirty_overflow|dirty rect outside frame"
	"dirty_big|dirty rect outside frame" "dirty_wrap|dirty rect outside frame"
	"stride_slack|frame exceeds mapping" "dirty_h_over|dirty rect outside frame" "dirty_zero_w|dirty rect outside frame"
	"dirty_zero_h|dirty rect outside frame" "truncate|shared memory truncated by the guest" "seq_back|sequence went backwards"
)

# stlr_check OUT: in the arm64 writer and g1 guest, publish() must contain a release store (stlr). A race is not
# testable deterministically, so this is a proxy: it does not prove the store targets seq_ready. x86_64 is TSO.
stlr_check() {
	local b t
	for b in writer g1_guest; do
		[ -f "$1/$b" ] || continue
		t="$(otool -tv "$1/$b" | awk '/^_publish:/{p=1; next} /^_[A-Za-z0-9_]+:$/{p=0} p')"
		[ -n "$t" ] && grep -qw stlr <<< "$t" || { echo "no stlr in publish() of $b"; return 1; }
	done
}

# cli OUT: size caps and shm creation refuse bad input
cli() {
	local o="$1"
	bridge_run "$o" bridge --size 5000x10 --render-to "$o/x.png" -- /usr/bin/true || true
	[ "$rc" = 2 ] || { echo "oversized --size accepted (rc=$rc)"; return 1; }
	: > "$o/exist.shm"
	perl -e 'alarm 20; exec @ARGV' "$o/bridge" --shm "$o/exist.shm" --render-to "$o/x.png" -- /usr/bin/true 2> "$o/err" && rc=0 || rc=$?
	[ "$rc" = 2 ] || { echo "existing shm path accepted (rc=$rc)"; return 1; }
	bridge_run "$o" bridge --render-to "$o/x.png" -- /usr/bin/perl -e 'for (3..30) { exit 9 if -e "/dev/fd/$_" }' || true
	grep -q '0 frames accepted' "$o/err" || { echo "the writer inherited a bridge fd: $(cat "$o/err")"; return 1; }
	bridge_run "$o" bridge --render-to "$o/x.png" -- /usr/bin/true || true
	[ "$rc" = 4 ] || { echo "writer that publishes nothing: rc=$rc"; return 1; }
	"$o/writer" "$o/nonexistent" 2> "$o/err" && rc=0 || rc=$?
	[ "$rc" = 3 ] && grep -q 'open failed' "$o/err" || { echo "writer on a missing file: rc=$rc"; return 1; }
	# crafted FILE W H HEADER_BYTES FB_OFFSET MAP_BYTES WANT: a header-only file the writer must refuse, rc 3 with WANT
	crafted() {
		python3 -I -c 'import struct,sys; a = [int(v) for v in sys.argv[2:]]; open(sys.argv[1], "wb").write(struct.pack("<IIII IIII Q", 0x42464D44, 1, a[2], 1, a[0], a[1], a[3], 0, a[4]).ljust(16384, b"\0"))' "$o/short.shm" "$2" "$3" "$4" "$5" "$6"
		"$o/writer" "$o/short.shm" 2> "$o/err" && rc=0 || rc=$?
		[ "$rc" = 3 ] && grep -q "$7" "$o/err" || { echo "writer on a crafted file ($7): rc=$rc: $(head -c 200 "$o/err")"; return 1; }
	}
	crafted x 256 192 16384 16384 16384 'mapping smaller than the frame' || return 1
	crafted x 2147483648 2147483648 16384 16384 16384 'frame size out of range' || return 1 # W*H*4 wraps to 0 in 64 bits
	crafted x 256 192 4096 16384 212992 'unsupported header layout' || return 1
	crafted x 256 192 16384 4096 212992 'unsupported header layout' || return 1
}

echo "===== gui (dmfb v1, dmac-bridge)"
echo "== build"
build "$HERE" "$RUN" || { echo "FAIL: build"; exit 2; }
build "$HERE" "$RUN" asan || { echo "FAIL: asan build"; exit 2; }
clang -arch arm64 -Wall -Werror -I"$HERE" "$HERE/layout_test.c" -o "$RUN/layout_test"
echo "== layout"
"$RUN/layout_test" || { echo "FAIL: layout"; exit 4; }
echo "== dmdraw: host unit test (ASan, UBSan) and mutation probes"
clang -arch arm64 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -I"$HERE" "$HERE/dmdraw_test.c" -o "$RUN/dmdraw_test" || { echo "FAIL: dmdraw build"; exit 2; }
"$RUN/dmdraw_test" || { echo "FAIL: dmdraw unit test"; exit 4; }
python3 -I "$HERE/dmdraw_probes.py" "$HERE" "$RUN/dmprobes" || { echo "FAIL: a dmdraw probe survived"; exit 4; }
echo "== G1a golden self-test"
python3 -I "$HERE/check_g1.py" selftest || { echo "FAIL: check_g1 self-test"; exit 4; }
echo "== writer is raw syscalls only"
[ -z "$(nm -u "$RUN/writer" "$RUN/hostile" | grep -v ':$' || true)" ] || { echo "FAIL: writer imports symbols"; nm -u "$RUN/writer"; exit 5; }
[ "$(otool -L "$RUN/writer" | tail -n +2 | wc -l | tr -d ' ')" = 1 ] || { echo "FAIL: writer links more than libSystem"; exit 5; }
echo "  ok: no imported symbols, only the libSystem load command that host dyld requires"
echo "== functional: offscreen render of the writer's frames (no window is created)"
functional "$RUN" || { echo "FAIL: functional"; exit 4; }
echo "== publish uses a release store"
stlr_check "$RUN" || { echo "FAIL: stlr"; exit 4; }
echo "== bridge and writer CLI negatives"
cli "$RUN" || { echo "FAIL: cli"; exit 4; }
echo "  ok"
echo "== sequence rules"
seq_equal "$RUN" || { echo "FAIL: seq_equal"; exit 4; }
flood "$RUN" || { echo "FAIL: flood"; exit 4; }
echo "  ok"
echo "== hostile writers: rejected with a message, bridge survives (plain build with MallocGuardEdges, then ASan build)"
for br in bridge bridge_asan; do
	for c in "${HOSTILE_CASES[@]}"; do
		hostile "$RUN" "$br" "${c%%|*}" "${c#*|}" || { echo "FAIL: hostile ${c%%|*} ($br)"; exit 4; }
	done
	echo "  ok: ${#HOSTILE_CASES[@]} hostile cases on $br"
done

echo "== mutation probes: each must make a check fail"
survived=0
# mut NAME FILE OLD NEW TARGET: TARGET is func, stlr, cli, seq_equal, flood or hostile:CASE; MUT2_OLD/NEW add a second edit
mut() {
	local name="$1" d="$RUN/mut/$1" ok
	python3 -I "$HERE/mutate.py" "$HERE" "$d" "$2" "$3" "$4" ${MUT2_OLD:+"$MUT2_OLD" "$MUT2_NEW"} || { echo "FAIL: mutation $name did not apply"; exit 2; }
	build "$d" "$d" || { echo "FAIL: mutation $name does not build"; exit 2; }
	case "$5" in
	func) functional "$d" > "$d/out" 2>&1 && ok=1 || ok=0 ;;
	stlr) stlr_check "$d" > "$d/out" 2>&1 && ok=1 || ok=0 ;;
	cli) cli "$d" > "$d/out" 2>&1 && ok=1 || ok=0 ;;
	seq_equal) seq_equal "$d" > "$d/out" 2>&1 && ok=1 || ok=0 ;;
	flood) flood "$d" > "$d/out" 2>&1 && ok=1 || ok=0 ;;
	hostile:*) local c="${5#hostile:}" w=""
		for e in "${HOSTILE_CASES[@]}"; do [ "${e%%|*}" = "$c" ] && w="${e#*|}"; done
		hostile "$d" bridge "$c" "$w" > "$d/out" 2>&1 && ok=1 || ok=0 ;;
	esac
	if [ "$ok" = 1 ]; then echo "  SURVIVED: $name"; survived=$((survived + 1)); else echo "  killed: $name"; fi
}
mut no-magic-check dmfb.h 'DMFB_FAIL("header magic changed")' '(void)0' hostile:magic
mut no-version-check dmfb.h 'DMFB_FAIL("header version mismatch")' '(void)0' hostile:version
mut no-config-recheck dmfb.h 'DMFB_SAME(map_bytes, "header field map_bytes changed");' '(void)0;' hostile:cfg_map_bytes
mut no-format-check dmfb.h 'DMFB_FAIL("unsupported pixel format")' '(void)0' hostile:format
mut no-zero-width dmfb.h 'out->width < 1 ||' '' hostile:zero_w
mut no-max-width dmfb.h 'out->width > cfg->max_width' '0' hostile:huge_w
mut no-max-height dmfb.h 'out->height > cfg->max_height' '0' hostile:huge_h
mut no-stride-min dmfb.h 'DMFB_FAIL("stride too small")' '(void)0' hostile:stride_small
mut no-stride-align dmfb.h 'DMFB_FAIL("stride not a multiple of 4")' '(void)0' hostile:stride_unaligned
mut no-capacity-check dmfb.h 'DMFB_FAIL("frame exceeds mapping")' '(void)0' hostile:stride_overflow
mut capacity-32bit dmfb.h '(uint64_t)out->stride * out->height > cap' '(uint32_t)((uint64_t)out->stride * out->height) > cap' hostile:stride_overflow
mut no-dirty-count dmfb.h 'DMFB_FAIL("dirty rect count too large")' '(void)0' hostile:dirty_count
mut no-dirty-rect-oob dmfb.h 'DMFB_FAIL("dirty rect outside frame")' '(void)0' hostile:dirty_oob
mut no-dirty-overflow dmfb.h 'r.x >= out->width || ' '' hostile:dirty_overflow
mut dirty-width-wrap dmfb.h 'r.w > out->width - r.x' 'r.x + r.w > out->width' hostile:dirty_wrap
mut no-seq-check bridge.m 'if (seq < b->last_ok) {' 'if (0) {' hostile:seq_back
mut rgba-not-bgra bridge.m 'kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst, p, NULL' 'kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast, p, NULL' func
mut not-premultiplied bridge.m 'kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst, p, NULL' 'kCGBitmapByteOrder32Little | kCGImageAlphaFirst, p, NULL' func
mut ignore-dirty-rects bridge.m 'if (s.dirty_count == 0 ||' 'if (1 ||' func
mut dirty-copy-short bridge.m '(size_t)s.dirty[i].w * 4);' '(size_t)s.dirty[i].w * 4 - 4);' func
mut ignore-stride bridge.m 'fb + (size_t)y * s.stride, (size_t)s.width * 4' 'fb + (size_t)y * s.width * 4, (size_t)s.width * 4' func
mut no-size-cap bridge.m 'w > DMFB_MAX_DIM ||' '0 ||' cli
mut no-exclusive-create bridge.m ' | O_EXCL' '' cli
mut writer-border-color writer.c 'return 0xFFFFFF00u;' 'return 0xFFFFFF01u;' func
mut writer-alpha-region writer.c 'return 0x80804000u;' 'return 0x80804010u;' func
mut no-guest-map-check dmfb_guest.h 'die("mapping smaller than the frame", 3);' '(void)0;' cli
mut no-dim-check dmfb_guest.h '*W > DMFB_MAX_DIM || *Hh > DMFB_MAX_DIM' '0' cli
mut no-layout-check dmfb_guest.h 'if (hd->header_bytes != DMFB_HEADER_BYTES || hd->fb_offset != DMFB_HEADER_BYTES) die("unsupported header layout", 3);' '(void)0;' cli
mut publish-plain-store dmfb_guest.h '__atomic_store_n(&H->seq_ready, s, __ATOMIC_RELEASE);' 'H->seq_ready = s;' stlr
mut no-sigbus-handler bridge.m 'sigaction(SIGBUS, &sa, NULL);' '(void)sa;' hostile:truncate
MUT2_OLD='posix_spawnattr_setflags(&at, POSIX_SPAWN_CLOEXEC_DEFAULT);' MUT2_NEW='(void)at;' \
	mut fd-inherited bridge.m ' | O_CLOEXEC' '' cli
mut no-dirty-h-check dmfb.h 'r.h > out->height - r.y' '0' hostile:dirty_h_over
mut cap-ignores-offset dmfb.h 'cap = cfg->map_bytes - cfg->fb_offset;' 'cap = cfg->map_bytes;' hostile:stride_slack
mut cap-exclusive dmfb.h '* out->height > cap)' '* out->height >= cap)' func
mut dirty-flush-right dmfb.h 'r.w > out->width - r.x' 'r.w >= out->width - r.x' func
mut dirty-flush-bottom dmfb.h 'r.h > out->height - r.y' 'r.h >= out->height - r.y' func
mut dirty-count-16 dmfb.h 'out->dirty_count > DMFB_MAX_DIRTY' 'out->dirty_count >= DMFB_MAX_DIRTY' func
mut dirty-w-weak dmfb.h 'r.w < 1 ||' 'r.w < 2 ||' func
mut no-dirty-zero-w dmfb.h 'r.w < 1 ||' '' hostile:dirty_zero_w
mut no-dirty-zero-h dmfb.h 'r.h < 1 ||' '' hostile:dirty_zero_h
mut seq-equal-rejected bridge.m 'if (seq < b->last_ok) {' 'if (seq <= b->last_ok) {' seq_equal
mut limit-first-8 bridge.m 'b->rejected <= 8' 'b->rejected < 8' flood
mut limit-first-9 bridge.m 'b->rejected <= 8' 'b->rejected <= 9' flood
mut limit-every-50 bridge.m '% 100 == 0' '% 50 == 0' flood
mut limit-no-periodic bridge.m ' || b->rejected % 100 == 0' '' flood
[ "$survived" = 0 ] || { echo "FAIL: $survived mutation(s) survived"; exit 4; }
echo "gui OK"
