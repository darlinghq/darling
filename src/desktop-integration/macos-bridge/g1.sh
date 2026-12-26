#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# G1a: the guest draws a scene with dmdraw.h into the dmfb mapping, the bridge dumps it offscreen (no window),
# check_g1.py compares exact pixels. Usage: g1.sh [arm64|x86_64|i386|ppc|all] (default all). Fresh run dir under <repo>/build-macos/gui; nothing is deleted.
set -euo pipefail
MODE="${1:-all}"
case "$MODE" in arm64 | x86_64 | i386 | ppc | all) ;; *) echo "usage: g1.sh [arm64|x86_64|i386|ppc|all]"; exit 2 ;; esac
export LC_ALL=C
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../.." && pwd)"
BUILD="$ROOT/build-macos/gui"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
SDK="$(xcrun --show-sdk-path)"
LIBSYS_DIR="$ROOT/src/startup/mldr/macos/libsystem"
FEX_RUN="$ROOT/src/startup/mldr/emu/fex/macos/run.sh"
FEX_OUT="${FEX_OUT:-$ROOT/build-macos/fex}"
PPC_RUN="$ROOT/src/startup/mldr/emu/ppc/macos/run.sh"
PPC_OUT="${PPC_OUT:-$ROOT/build-macos/ppc}"
PPC_BUILD="$ROOT/build-macos/ppc"
PPC_PREFIX="${PPC_PREFIX:-$ROOT/build-macos/toolchain/prefix}"
PPC_T=powerpc-apple-darwin8
PPCC="$PPC_PREFIX/bin/$PPC_T"
PPCSRC="$ROOT/tests/mldr/macos/ppcguest"
LD64="${LD64:-$PPC_PREFIX/bin/$PPC_T-ld}"
mkdir -p "$BUILD"
RUN="$(mktemp -d "$BUILD/g1.XXXXXX")"
NSHM=0
FW=(-framework AppKit -framework QuartzCore -framework ImageIO -framework CoreGraphics)

# build_guest SRC OUT: the arm64 guest, freestanding, raw syscalls
build_guest() {
	clang -arch arm64 -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector -nostdlib -Wl,-e,_main \
		-L"$SDK/usr/lib" -lSystem "$1/g1_guest.c" -o "$2/g1_guest" && codesign -s - -f "$2/g1_guest" 2> /dev/null
}

# build_x86 SRC OUT: the x86_64 guest, linked against the private libSystem stubs in $LIBSYS (see the x86_64 section)
build_x86() {
	clang -arch x86_64 -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -nostdlib -Wl,-e,_main \
		-Wl,-no_fixup_chains -Wl,-bind_at_load -L"$LIBSYS/tbd" -lSystem "$1/g1_guest.c" -o "$2/g1_x86" && codesign -s - -f "$2/g1_x86" 2> /dev/null
}

# build_i386 SRC OUT: the i386 guest, linked against the private i386 libSystem dylib via cctools-port ld64
build_i386() {
	clang -target i386-apple-macos10.6 -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -fno-pic \
		-c "$1/g1_guest.c" -o "$2/g1_i386.o" &&
		"$LD64" -arch i386 -macosx_version_min 10.6 -e _main -bind_at_load -o "$2/g1_i386" "$2/g1_i386.o" "$LIBSYS32/libSystem.B.dylib"
}

# build_ppc SRC OUT: the ppc guest, linked against the private ppc libSystem dylib via powerpc-apple-darwin8-ld
build_ppc() {
	"$PPCC-gcc" -c -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector -fno-tree-loop-distribute-patterns \
		"$1/g1_guest.c" -o "$2/g1_ppc.o" &&
		"$PPCC-ld" -arch ppc -macosx_version_min 10.6 -e start -pagezero_size 0x4000 \
		-o "$2/g1_ppc" "$PPCLIB/crt.o" "$2/g1_ppc.o" "$PPCLIB/libSystem.B.dylib"
}

setup_fex() {
	if [ -x "$FEX_OUT/fex_host" ]; then
		FEXHOST="$FEX_OUT/fex_host"
	else
		mkdir -p /tmp/agent-locks
		lockf -t 1200 /tmp/agent-locks/darling-fex-build.lock env BUILD_ONLY=1 OUT="$FEX_OUT" bash "$FEX_RUN" > "$RUN/fex.log" 2>&1 || { tail -20 "$RUN/fex.log"; echo "FAIL: cannot build the FEX harness"; exit 1; }
		FEXHOST="$FEX_OUT/fex_host"
	fi
}

setup_ppc() {
	[ -x "$PPCC-gcc" ] && [ -x "$PPCC-as" ] && [ -x "$PPCC-ld" ] && [ -x "$PPCC-nm" ] || { echo "FAIL: ppc toolchain missing at $PPC_PREFIX"; exit 2; }
	mkdir -p "$PPC_BUILD" /tmp/agent-locks
	lockf -t 1200 /tmp/agent-locks/darling-ppc-build.lock /bin/bash -c '
		set -euo pipefail
		ppc_out="$1"; ppc_build="$2"; ppc_run="$3"; ppc_src="$4"; mldr_dir="$5"; jobs="$6"
		if [ ! -d "$ppc_build/dolphin-ppc" ] && [ -f "$ppc_out/dolphin-ppc/.darwin-patched" ]; then
			[ ! -e "$ppc_build/dolphin-ppc.partial" ] || { echo "FAIL: stale $ppc_build/dolphin-ppc.partial exists"; exit 1; }
			cp -R "$ppc_out/dolphin-ppc" "$ppc_build/dolphin-ppc.partial"
			mv "$ppc_build/dolphin-ppc.partial" "$ppc_build/dolphin-ppc"
		fi
		exec env BUILD_ONLY=1 OUT="$ppc_build" PPC_EXTRA_TARGETS=ppcg_host PPCG_HOST_SRC="$ppc_src/ppcg_host.c" PPCG_MLDR_DIR="$mldr_dir" JOBS="$jobs" /bin/bash "$ppc_run"
	' _ "$PPC_OUT" "$PPC_BUILD" "$PPC_RUN" "$PPCSRC" "$ROOT/src/startup/mldr/macos" "${JOBS:-4}" > "$RUN/ppc.log" 2>&1 || { tail -30 "$RUN/ppc.log"; echo "FAIL: cannot build ppcg_host"; exit 1; }
	PPCHOST="$PPC_BUILD/build/ppcg_host"
	PPCLIB="$RUN/ppclib"; mkdir -p "$PPCLIB"
	"$PPCC-as" -arch ppc -o "$PPCLIB/libsystem.o" "$PPCSRC/libsystem_ppc.s"
	"$PPCC-ld" -arch ppc -macosx_version_min 10.6 -dylib -install_name /usr/lib/libSystem.B.dylib -o "$PPCLIB/libSystem.B.dylib" "$PPCLIB/libsystem.o"
	"$PPCC-as" -arch ppc -o "$PPCLIB/crt.o" "$PPCSRC/crt_ppc.s"
}

# publish_stlr BIN: publish() of an arm64 guest has a release store (a proxy: it does not prove the target is seq_ready)
publish_stlr() { local t; t="$(otool -tv "$1" | awk '/^_publish:/{p=1; next} /^_[A-Za-z0-9_]+:$/{p=0} p')"; [ -n "$t" ] && grep -qw stlr <<< "$t"; }

# scene OUT GUEST...: bridge spawns the guest (after --), dumps the raw frame and the PNG, both must match the golden
scene() {
	local o="$1"; shift
	NSHM=$((NSHM + 1)); rc=0
	perl -e 'alarm 60; exec @ARGV' "$RUN/bridge" --shm "$o/s$NSHM.shm" --render-to "$o/g1.png" --dump-bgra "$o/g1.raw" -- "$@" '{shm}' 2> "$o/err" || rc=$?
	[ "$rc" = 0 ] || { echo "bridge rc=$rc: $(head -c 300 "$o/err")"; return 1; }
	grep -q '3 accepted, 0 rejected' "$o/err" || { echo "unexpected counts: $(cat "$o/err")"; return 1; }
	python3 -I "$HERE/check_g1.py" raw "$o/g1.raw" || return 1
	python3 -I "$HERE/check_g1.py" png "$o/g1.png" || return 1
}

# hostile OUT BRIDGE CASE REASON: real frame 1, then one bad frame; rc 3, the reason, 1 accepted and 1 rejected, frame 1 kept
hostile() {
	local o="$1" br="$2" c="$3" want="$4"
	NSHM=$((NSHM + 1)); rc=0
	MallocGuardEdges=1 MallocScribble=1 perl -e 'alarm 60; exec @ARGV' "$br" --shm "$o/h$NSHM.shm" --dump-bgra "$o/h.raw" -- "$RUN/g1_guest" '{shm}' "$c" 2> "$o/err" || rc=$?
	[ "$rc" = 3 ] || { echo "$c: rc=$rc (want 3): $(head -c 300 "$o/err")"; return 1; }
	grep -qF "REJECT: $want" "$o/err" || { echo "$c: no 'REJECT: $want': $(head -c 300 "$o/err")"; return 1; }
	grep -q '1 accepted, 1 rejected' "$o/err" || { echo "$c: wrong counts: $(tail -1 "$o/err")"; return 1; }
	python3 -I "$HERE/check_g1.py" raw "$o/h.raw" frame1 > /dev/null || { echo "$c: frame 1 was not kept"; return 1; }
}
HOSTILE_CASES=("stride_small|stride too small" "seq_back|sequence went backwards" "truncate|shared memory truncated by the guest")

echo "===== G1a scene (dmdraw.h, offscreen)"
echo "== build and golden self-test"
clang -arch arm64 -O1 -Wall -Wextra -Werror -fobjc-arc "${FW[@]}" "$HERE/bridge.m" -o "$RUN/bridge" && codesign -s - -f "$RUN/bridge" 2> /dev/null || { echo "FAIL: bridge build"; exit 2; }
python3 -I "$HERE/check_g1.py" selftest || { echo "FAIL: selftest"; exit 4; }

echo "== font table: dmdraw.h glyphs equal the golden's independent table"
clang -arch arm64 -O1 -Wall -Wextra -Werror -I"$HERE" "$HERE/dmdraw_test.c" -o "$RUN/dmdraw_glyphs" && "$RUN/dmdraw_glyphs" glyphs > "$RUN/glyphs.txt" || { echo "FAIL: glyph dump"; exit 2; }
python3 -I "$HERE/check_g1.py" glyphs "$RUN/glyphs.txt" || { echo "FAIL: glyph tables differ"; exit 4; }

if [ "$MODE" = arm64 ] || [ "$MODE" = all ]; then
	build_guest "$HERE" "$RUN" || { echo "FAIL: guest build"; exit 2; }
	echo "== arm64 guest is raw syscalls only"
	[ -z "$(nm -u "$RUN/g1_guest" | grep -v ':$' || true)" ] || { echo "FAIL: guest imports symbols"; exit 5; }
	publish_stlr "$RUN/g1_guest" || { echo "FAIL: no release store in publish()"; exit 5; }
	echo "== arm64 scene: 3 frames, dirty rects, exact pixels"
	scene "$RUN" "$RUN/g1_guest" || { echo "FAIL: arm64 scene"; exit 4; }
	cp "$RUN/g1.raw" "$RUN/arm64.raw"
	echo "== hostile frames after real content: rejected with a message, frame 1 stays"
	for c in "${HOSTILE_CASES[@]}"; do hostile "$RUN" "$RUN/bridge" "${c%%|*}" "${c#*|}" || { echo "FAIL: hostile ${c%%|*}"; exit 4; }; done
	echo "  ok: ${#HOSTILE_CASES[@]} cases"
fi

if [ "$MODE" = x86_64 ] || [ "$MODE" = all ]; then
	echo "== x86_64 guest under FEX on the private libSystem (no Rosetta)"
	setup_fex
	LIBSYS="$RUN/libsys"; mkdir -p "$LIBSYS/tbd"
	"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$LIBSYS" x86_64 > "$LIBSYS/build.log" 2>&1 || { cat "$LIBSYS/build.log"; echo "FAIL: libSystem build"; exit 1; }
	cp "$LIBSYS_DIR/libSystem_x86_64.tbd" "$LIBSYS/tbd/libSystem.tbd"
	build_x86 "$HERE" "$RUN" || { echo "FAIL: x86_64 guest build"; exit 2; }
	[ "$(lipo -archs "$RUN/g1_x86")" = x86_64 ] || { echo "FAIL: guest is not x86_64"; exit 5; }
	[ "$(nm -u "$RUN/g1_x86" | grep -v ':$' | sed 's/^ *//' | sort | tr '\n' ' ')" = "_exit _mmap _munmap _nanosleep _open _write " ] || { echo "FAIL: unexpected imports"; nm -u "$RUN/g1_x86"; exit 5; }
	scene "$RUN" "$FEXHOST" --libsystem "$LIBSYS/libSystem.B.dylib" "$RUN/g1_x86" || { echo "FAIL: x86_64 scene"; exit 4; }
	grep -q '^fex_host: host arch=arm64 rosetta_translated=0$' "$RUN/err" || { echo "FAIL: not native arm64 FEX"; exit 4; }
	cp "$RUN/g1.raw" "$RUN/x86_64.raw"
	if [ "$MODE" = all ]; then
		cmp "$RUN/arm64.raw" "$RUN/x86_64.raw" || { echo "FAIL: arm64 and x86_64 frames differ"; exit 4; }
		echo "  ok: the arm64 and x86_64 raw frames are byte-identical"
	fi
fi

if [ "$MODE" = i386 ] || [ "$MODE" = all ]; then
	echo "== i386 guest under FEX on the private i386 libSystem (no Rosetta)"
	[ -x "$LD64" ] || { echo "FAIL: no cctools-port ld64 at $LD64"; exit 2; }
	export LD64
	setup_fex
	LIBSYS32="$RUN/libsys32"; mkdir -p "$LIBSYS32"
	"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$LIBSYS32" i386 > "$LIBSYS32/build.log" 2>&1 || { cat "$LIBSYS32/build.log"; echo "FAIL: i386 libSystem build"; exit 1; }
	build_i386 "$HERE" "$RUN" || { echo "FAIL: i386 guest build"; exit 2; }
	file "$RUN/g1_i386" | grep -q 'Mach-O executable i386' || { echo "FAIL: guest is not i386"; exit 5; }
	[ "$(nm -u "$RUN/g1_i386" | grep -v ':$' | sed 's/^ *//' | sort | tr '\n' ' ')" = "_exit _mmap _munmap _nanosleep _open _write dyld_stub_binder " ] || { echo "FAIL: unexpected i386 imports"; nm -u "$RUN/g1_i386"; exit 5; }
	scene "$RUN" "$FEXHOST" --mode i386 --libsystem "$LIBSYS32/libSystem.B.dylib" "$RUN/g1_i386" || { echo "FAIL: i386 scene"; exit 4; }
	grep -q '^fex_host: host arch=arm64 rosetta_translated=0$' "$RUN/err" || { echo "FAIL: not native arm64 FEX"; exit 4; }
	grep -q '^fex_host: guest mode=i386 ' "$RUN/err" || { echo "FAIL: not i386 mode"; exit 4; }
	cp "$RUN/g1.raw" "$RUN/i386.raw"
	if [ "$MODE" = all ]; then
		cmp "$RUN/arm64.raw" "$RUN/i386.raw" || { echo "FAIL: arm64 and i386 frames differ"; exit 4; }
		echo "  ok: the arm64 and i386 raw frames are byte-identical"
	fi
fi

if [ "$MODE" = ppc ] || [ "$MODE" = all ]; then
	echo "== ppc guest under Dolphin PPC on the private ppc libSystem (no Rosetta)"
	setup_ppc
	build_ppc "$HERE" "$RUN" || { echo "FAIL: ppc guest build"; exit 2; }
	file "$RUN/g1_ppc" | grep -q 'Mach-O executable ppc' || { echo "FAIL: guest is not ppc"; exit 5; }
	[ "$("$PPCC-nm" -u "$RUN/g1_ppc" | awk '{print $NF}' | sort | tr '\n' ' ')" = "__exit _mmap _munmap _nanosleep _open _write " ] || { echo "FAIL: unexpected ppc imports"; "$PPCC-nm" -u "$RUN/g1_ppc"; exit 5; }
	scene "$RUN" "$PPCHOST" --libsystem "$PPCLIB/libSystem.B.dylib" --alarm 60 "$RUN/g1_ppc" || { echo "FAIL: ppc scene"; exit 4; }
	grep -q '^ppcg_host: host arch=arm64 rosetta_translated=0 ' "$RUN/err" || { echo "FAIL: not native arm64 Dolphin PPC"; exit 4; }
	cp "$RUN/g1.raw" "$RUN/ppc.raw"
	if [ "$MODE" = all ]; then
		cmp "$RUN/arm64.raw" "$RUN/ppc.raw" || { echo "FAIL: arm64 and ppc frames differ"; exit 4; }
		echo "  ok: the arm64 and ppc raw frames are byte-identical"
	fi
fi

echo "== mutation probes: each edited guest copy must fail the scene check"
survived=0
if [ "$MODE" = arm64 ] || [ "$MODE" = all ]; then
	# mut NAME FILE OLD NEW: the edit is made in a scratch copy of the sources, the original bridge is reused
	mut() {
		local d="$RUN/mut/$1"
		python3 -I "$HERE/mutate.py" "$HERE" "$d" "$2" "$3" "$4" || { echo "FAIL: mutation $1 did not apply"; exit 2; }
		build_guest "$d" "$d" || { echo "FAIL: mutation $1 does not build"; exit 2; }
		if scene "$d" "$d/g1_guest" > "$d/out" 2>&1; then echo "  SURVIVED: $1"; survived=$((survived + 1)); else echo "  killed: $1"; fi
	}
	# every drawing call of frames 1 and 2 removed in turn
	while IFS= read -r n; do
		d="$RUN/mut/del$n"; mkdir -p "$d"
		for f in "$HERE"/*.[chm]; do cp "$f" "$d/"; done
		sed "${n}d" "$HERE/g1_guest.c" > "$d/g1_guest.c"
		build_guest "$d" "$d" || { echo "FAIL: deleting line $n does not build"; exit 2; }
		if scene "$d" "$d/g1_guest" > "$d/out" 2>&1; then echo "  SURVIVED: delete g1_guest.c:$n"; survived=$((survived + 1)); else echo "  killed: delete g1_guest.c:$n"; fi
	done < <(grep -n -E '^	dm_(clear|rect|circle|line|outline|text)\(f,|^	dm_text\(&f,' "$HERE/g1_guest.c" | cut -d: -f1)
	# bmut NAME FILE OLD NEW CASE: the bridge side is mutated and rebuilt, the guest is the original
	bmut() {
		local d="$RUN/mut/$1" w="" e
		python3 -I "$HERE/mutate.py" "$HERE" "$d" "$2" "$3" "$4" || { echo "FAIL: mutation $1 did not apply"; exit 2; }
		clang -arch arm64 -O1 -Wall -Wextra -Werror -fobjc-arc "${FW[@]}" "$d/bridge.m" -o "$d/bridge" && codesign -s - -f "$d/bridge" 2> /dev/null || { echo "FAIL: mutation $1 does not build"; exit 2; }
		for e in "${HOSTILE_CASES[@]}"; do [ "${e%%|*}" = "$5" ] && w="${e#*|}"; done
		if hostile "$d" "$d/bridge" "$5" "$w" > "$d/out" 2>&1; then echo "  SURVIVED: $1"; survived=$((survived + 1)); else echo "  killed: $1"; fi
	}
	bmut bridge-no-stride-check dmfb.h 'DMFB_FAIL("stride too small")' '(void)0' stride_small
	bmut bridge-no-seq-check bridge.m 'if (seq < b->last_ok) {' 'if (0) {' seq_back
	bmut bridge-no-sigbus-handler bridge.m 'sigaction(SIGBUS, &sa, NULL);' '(void)sa;' truncate
	python3 -I "$HERE/mutate.py" "$HERE" "$RUN/mut/plain" dmfb_guest.h '__atomic_store_n(&H->seq_ready, s, __ATOMIC_RELEASE);' 'H->seq_ready = s;' && build_guest "$RUN/mut/plain" "$RUN/mut/plain" || { echo "FAIL: plain-store mutation"; exit 2; }
	if publish_stlr "$RUN/mut/plain/g1_guest"; then echo "  SURVIVED: plain-store"; survived=$((survived + 1)); else echo "  killed: plain-store"; fi
	mut frame3-declared g1_guest.c 'set_dirty(0, (dmfb_rect){1, 1, 1, 1});' 'set_dirty(0, (dmfb_rect){100, 30, 16, 16});'
	mut dirty-too-narrow g1_guest.c '(dmfb_rect){60, 160, 130, 14}' '(dmfb_rect){60, 160, 129, 14}'
	mut dirty-too-narrow2 g1_guest.c '(dmfb_rect){200, 172, 23, 7}' '(dmfb_rect){200, 172, 22, 7}'
	mut dirty-too-short g1_guest.c '(dmfb_rect){200, 172, 23, 7}' '(dmfb_rect){200, 172, 23, 6}'
	mut one-dirty-rect g1_guest.c 'set_frame(W, Hh, W * 4, 2);' 'set_frame(W, Hh, W * 4, 1);'
	mut circle-body dmdraw.h '		dm_span(f, cx, cy + y, x, argb);
	' '		(void)0;
	'
	mut line-dx dmdraw.h 'int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1,' 'int32_t dx = x1 > x0 ? x1 - x0 + 1 : x0 - x1,'
	mut blend-no-rounding dmdraw.h '* inv + 127u)' '* inv + 0u)'
	mut glyph-K-row dmdraw.h '0b10010, 0b10001}, /* K */' '0b10010, 0b10011}, /* K */'
	mut glyph-9-row dmdraw.h '0b00010, 0b01100}, /* 9 */' '0b00010, 0b01101}, /* 9 */'
	mut glyph-row dmdraw.h '{0b11110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11110}, /* D */' '{0b11110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11100}, /* D */'
	mut text-advance dmdraw.h 'x += 6 * sc' 'x += 5 * sc'
	mut scale-loops dmdraw.h 'x + col * sc, (int64_t)y + row * sc, sc, sc' 'x + row * sc, (int64_t)y + col * sc, sc, sc'
fi

if [ "$MODE" = x86_64 ] || [ "$MODE" = all ]; then
	# xmut NAME FILE OLD NEW: as mut, but the guest is x86_64 and runs under FEX; the harness or the guest must say why in err
	xmut() {
		local d="$RUN/mut/$1"
		python3 -I "$HERE/mutate.py" "$HERE" "$d" "$2" "$3" "$4" || { echo "FAIL: mutation $1 did not apply"; exit 2; }
		build_x86 "$d" "$d" || { echo "FAIL: mutation $1 does not build"; exit 2; }
		if scene "$d" "$FEXHOST" --libsystem "$LIBSYS/libSystem.B.dylib" "$d/g1_x86" > "$d/out" 2>&1; then
			echo "  SURVIVED: $1"; survived=$((survived + 1))
		else echo "  killed: $1"; fi
	}
	xmut x86-signed-alpha-shift dmdraw.h 'uint32_t inv = 255u - (s >> 24)' 'uint32_t inv = 255u - (uint32_t)((int32_t)s >> 24)'
	xmut x86-circle-body dmdraw.h '		dm_span(f, cx, cy + y, x, argb);
' '		(void)0;
'
	xmut x86-map-short dmfb_guest.h 'm = dmg_mmap((unsigned long)map_bytes, *fd);' 'm = dmg_mmap((unsigned long)map_bytes - 16384, *fd);'
	grep -q 'guest memory fault' "$RUN/mut/x86-map-short/err" || { echo "  FAIL: the short mapping did not end in a reported guest fault"; survived=$((survived + 1)); }
fi

if [ "$MODE" = i386 ] || [ "$MODE" = all ]; then
	imut() {
		local d="$RUN/mut/$1"
		python3 -I "$HERE/mutate.py" "$HERE" "$d" "$2" "$3" "$4" || { echo "FAIL: mutation $1 did not apply"; exit 2; }
		build_i386 "$d" "$d" || { echo "FAIL: mutation $1 does not build"; exit 2; }
		if scene "$d" "$FEXHOST" --mode i386 --libsystem "$LIBSYS32/libSystem.B.dylib" "$d/g1_i386" > "$d/out" 2>&1; then
			echo "  SURVIVED: $1"; survived=$((survived + 1))
		else echo "  killed: $1"; fi
	}
	imut i386-signed-alpha-shift dmdraw.h 'uint32_t inv = 255u - (s >> 24)' 'uint32_t inv = 255u - (uint32_t)((int32_t)s >> 24)'
	imut i386-wrong-pixel-order dmdraw.h 'static inline uint32_t dm_px_le(uint32_t v) { return v; }' 'static inline uint32_t dm_px_le(uint32_t v) { return __builtin_bswap32(v); }'
	imut i386-mmap-unaligned-off dmfb_guest.h 'extern int dmg_c_nanosleep(const int32_t *, int32_t *) __asm__("_nanosleep");
static inline long dmg_open(const char *p) { return dmg_c_open(p, 2 /* O_RDWR */); }
static inline long dmg_mmap(unsigned long n, long fd) { return (long)dmg_c_mmap(0, n, 3, 1 /* MAP_SHARED */, (int)fd, 0); }' 'extern int dmg_c_nanosleep(const int32_t *, int32_t *) __asm__("_nanosleep");
static inline long dmg_open(const char *p) { return dmg_c_open(p, 2 /* O_RDWR */); }
static inline long dmg_mmap(unsigned long n, long fd) { return (long)dmg_c_mmap(0, n, 3, 1 /* MAP_SHARED */, (int)fd, 4096); }'
	grep -q 'mmap of the header failed' "$RUN/mut/i386-mmap-unaligned-off/err" || { echo "  FAIL: i386 unaligned offset did not fail at header mmap"; survived=$((survived + 1)); }
	imut i386-map-short dmfb_guest.h 'm = dmg_mmap((unsigned long)map_bytes, *fd);' 'm = dmg_mmap((unsigned long)map_bytes - 16384, *fd);'
	grep -q 'guest memory fault' "$RUN/mut/i386-map-short/err" || { echo "  FAIL: i386 short mapping did not report guest memory fault"; survived=$((survived + 1)); }
fi

if [ "$MODE" = ppc ] || [ "$MODE" = all ]; then
	pmut() {
		local d="$RUN/mut/$1"
		python3 -I "$HERE/mutate.py" "$HERE" "$d" "$2" "$3" "$4" || { echo "FAIL: mutation $1 did not apply"; exit 2; }
		build_ppc "$d" "$d" || { echo "FAIL: mutation $1 does not build"; exit 2; }
		if scene "$d" "$PPCHOST" --libsystem "$PPCLIB/libSystem.B.dylib" --alarm 60 "$d/g1_ppc" > "$d/out" 2>&1; then
			echo "  SURVIVED: $1"; survived=$((survived + 1))
		else echo "  killed: $1"; fi
	}
	pmut ppc-no-be-pixel-swap dmdraw.h 'static inline uint32_t dm_px_le(uint32_t v) { return __builtin_bswap32(v); }' 'static inline uint32_t dm_px_le(uint32_t v) { return v; }'
	pmut ppc-no-be-header-swap dmfb.h 'static inline uint32_t dmfb_le32(uint32_t v) { return __builtin_bswap32(v); }' 'static inline uint32_t dmfb_le32(uint32_t v) { return v; }'
	pmut ppc-map-short dmfb_guest.h 'm = dmg_mmap((unsigned long)map_bytes, *fd);' 'm = dmg_mmap((unsigned long)map_bytes - 16384, *fd);'
	grep -q 'guest exception' "$RUN/mut/ppc-map-short/err" || { echo "  FAIL: ppc short mapping did not report guest exception"; survived=$((survived + 1)); }
	# ppc-no-map-shared: build a mutated ppcg_host in scratch dir and confirm the ppc guest fails
	d="$RUN/mut/ppc-no-map-shared"; mkdir -p "$d"
	python3 -I -c 'import sys; s=open(sys.argv[1]).read(); o=sys.argv[3]; n=sys.argv[4]; assert s.count(o)==1, o; open(sys.argv[2],"w").write(s.replace(o,n,1))' \
		"$PPCSRC/ppcg_host.c" "$d/ppcg_host.c" \
		'if ((flags & MAP_FIXED_) || ((flags & MAP_SHARED_) && (flags & MAP_ANON_))) return EINVAL;' \
		'if ((flags & MAP_SHARED_) || (flags & MAP_FIXED_)) return EINVAL;' || { echo "FAIL: ppc-no-map-shared did not apply"; exit 2; }
	cc -arch arm64 -O2 -I"$ROOT/src/startup/mldr/emu/ppc" -I"$ROOT/src/startup/mldr/macos" -I"$ROOT/src/startup/mldr" -c "$d/ppcg_host.c" -o "$d/ppcg_host.o" || { echo "FAIL: ppc-no-map-shared compile"; exit 2; }
	c++ -arch arm64 -O2 -o "$d/ppcg_host" "$d/ppcg_host.o" \
		"$PPC_BUILD/build/CMakeFiles/ppcg_host.dir$ROOT/src/startup/mldr/macos/macho_map.c.o" \
		"$PPC_BUILD/build/CMakeFiles/ppcg_host.dir$ROOT/src/startup/mldr/macos/gmem.c.o" \
		"$PPC_BUILD/build/CMakeFiles/ppcg_host.dir$ROOT/src/startup/mldr/macos/binder.c.o" \
		"$PPC_BUILD/build/CMakeFiles/ppcg_host.dir/darwin_ppc.cpp.o" \
		"$PPC_BUILD/build/dolphin-ppc/libdolphin-ppc.a" -Wl,-rpath,/opt/homebrew/lib -L/opt/homebrew/lib -lfmt && codesign -s - -f "$d/ppcg_host" 2> /dev/null || { echo "FAIL: ppc-no-map-shared link"; exit 2; }
	if scene "$d" "$d/ppcg_host" --libsystem "$PPCLIB/libSystem.B.dylib" --alarm 60 "$RUN/g1_ppc" > "$d/out" 2>&1; then
		echo "  SURVIVED: ppc-no-map-shared"; survived=$((survived + 1))
	else
		grep -q 'mmap of the header failed' "$d/err" || { echo "  FAIL: ppc-no-map-shared did not fail at header mmap"; survived=$((survived + 1)); }
		echo "  killed: ppc-no-map-shared"
	fi
fi
[ "$survived" = 0 ] || { echo "FAIL: $survived mutation(s) survived"; exit 4; }
echo "g1 OK"
