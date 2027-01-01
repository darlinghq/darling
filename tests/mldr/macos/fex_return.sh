#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# A guest main that returns: with libSystem loaded its exit(3) runs (atexit, destructors, stdio flush) as under dyld;
# without it the raw exit call. Both guest widths, compared with the same source on the host libSystem.
# Env: FEX_OUT, OUT, HOST_OUT, MUSL, LD64 (i386, see tests/mldr/macos/i386guest/run.sh).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
MLDR="$REPO/src/startup/mldr/macos"
LIBSYS="$MLDR/libsystem"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
OUT="${OUT:-$REPO/build-macos/tests}"
SB="$OUT/fex_return"
HOST_OUT="${HOST_OUT:-$SB/host}"
export MUSL="${MUSL:-$REPO/build-macos/musl}"
export LD64="${LD64:-$REPO/build-macos/toolchain/prefix/bin/powerpc-apple-darwin8-ld}"
fail() { echo "FAIL: $*"; exit 4; }
. "$MLDR/host/host_arch.sh"
[ -x "$LD64" ] || { echo "FAIL: no cctools-port ld64 at $LD64 (run tests/mldr/macos/probes/toolchain/run.sh or set LD64)"; exit 2; }
mkdir -p "$HOST_OUT" "$SB/x86_64" "$SB/i386" "$SB/g"

BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$HOST_OUT" "$FEX_DIR/run.sh"
B="$FEX_OUT/build"
HOST="$HOST_OUT/fex_host"
FLAGS="$(ninja -C "$B" -t commands FEXCore | grep 'Interface/Core/Core.cpp$' | sed -e 's|^[^ ]* ||' -e 's| -MD .*||' || true)"
[ -n "$FLAGS" ] || fail "cannot read FEXCore compile flags from $B"
LIBS="$(find "$B" -name '*.a' ! -name 'libJemallocLibs.a' | sort | tr '\n' ' ')"

cat > "$SB/g/ret.c" <<'EOF'
extern int printf(const char *, ...);
extern int atexit(void (*)(void));
extern int atoi(const char *);
/* a callee's frame is 16-byte aligned only if every caller kept the stack as the ABI wants it */
__attribute__((noinline)) static int aligned(void) { return ((unsigned long)__builtin_frame_address(0) & 15) == (sizeof(long) == 4 ? 8 : 0); }
static void first(void) { printf("|atexit1"); }
static void second(void) { printf("|atexit2 aligned=%d", aligned()); }
__attribute__((constructor)) static void up(void) { printf("ctor|"); }
__attribute__((destructor)) static void down(void) { printf("|dtor"); }
int main(int argc, char **argv)
{
	atexit(first);
	atexit(second);
	printf("main");
	return argc > 1 ? atoi(argv[1]) : 0;
}
EOF
CF=(-O2 -fno-builtin -fno-stack-protector -fno-omit-frame-pointer)
clang -arch "$HOST_ARCH" "${CF[@]}" "$SB/g/ret.c" -o "$SB/g/ref"
codesign -s - -f "$SB/g/ref" 2>/dev/null
for a in x86_64 i386; do
	/bin/bash "$LIBSYS/build.sh" "$LIBSYS" "$SB/$a" "$a" >"$SB/$a/build.log" 2>&1 || { tail -30 "$SB/$a/build.log"; exit 1; }
done
RES="$(clang -print-resource-dir)/include"
clang -target x86_64-apple-macos10.12 "${CF[@]}" -ffreestanding -nostdinc -isystem "$LIBSYS/libc/include" -isystem "$RES" -c "$SB/g/ret.c" -o "$SB/g/ret64.o"
mkdir -p "$SB/g/tbd"
cp "$LIBSYS/libSystem_x86_64.tbd" "$SB/g/tbd/libSystem.tbd"
clang -target x86_64-apple-macos10.12 -nostdlib -Wl,-no_fixup_chains -Wl,-bind_at_load -L"$SB/g/tbd" -lSystem "$SB/g/ret64.o" -o "$SB/g/x86_64"
clang -target i386-apple-macos10.6 "${CF[@]}" -ffreestanding -fno-pic -c "$SB/g/ret.c" -o "$SB/g/ret32.o"
"$LD64" -arch i386 -macosx_version_min 10.6 -e _main -bind_at_load -headerpad 0x1000 -o "$SB/g/i386" "$SB/g/ret32.o" "$SB/i386/libSystem.B.dylib"

# Without libSystem: return 5 from the entry point.
python3 -I - "$FEX_DIR/mkguest.py" "$SB/g" <<'PY'
import pathlib, sys
ns = {}
exec(pathlib.Path(sys.argv[1]).read_text().rsplit("\nmain()", 1)[0], ns)
ns["i386_code"] = lambda mode, msg: ns["mov_eax"](5) + b"\xC3"
ns["x64_hello_code"] = lambda msg: ns["mov_eax"](5) + b"\xC3"
for fmt in ("i386", "x86_64"):
    pathlib.Path(sys.argv[2], "bare_" + fmt).write_bytes(ns["build_macho"](fmt, "hello"))
PY

run() { # BIN ARCH [ARGS...]; sets rc, output in $SB/out and $SB/err
	local bin="$1" a="$2"
	shift 2
	rc=0
	perl -e 'alarm 20; exec @ARGV' "$bin" --mode "$a" --libsystem "$SB/$a/libSystem.B.dylib" "$SB/g/$a" ${1+"$@"} >"$SB/out" 2>"$SB/err" || rc=$?
}
host_ref() { hrc=0; "$SB/g/ref" "$1" >"$SB/ref.out" || hrc=$?; }

host_ref 3
[ "$hrc" = 3 ] && [ "$(cat "$SB/ref.out")" = "ctor|main|atexit2 aligned=1|atexit1|dtor" ] || fail "host reference: rc=$hrc $(cat "$SB/ref.out")"
for a in x86_64 i386; do
	for st in 0 3 255; do
		host_ref "$st"
		run "$HOST" "$a" "$st"
		{ [ "$rc" = "$hrc" ] && cmp -s "$SB/out" "$SB/ref.out"; } || fail "$a return $st: rc=$rc (host $hrc) out='$(cat "$SB/out")': $(tail -3 "$SB/err")"
	done
	# the host keeps status & 0377 (256 -> 0, -1 -> 255); fex_host refuses both, after the handlers ran
	for pair in 256:0 -1:255 70:70; do
		st="${pair%%:*}" want="${pair#*:}"
		host_ref "$st"
		run "$HOST" "$a" "$st"
		{ [ "$hrc" = "$want" ] && [ "$rc" = 70 ] && cmp -s "$SB/out" "$SB/ref.out" && grep -qE "^fex_host: guest exit status [0-9]+ is out of range or reserved" "$SB/err"; } || fail "$a return $st: rc=$rc (host $hrc) out='$(cat "$SB/out")': $(tail -3 "$SB/err")"
	done
	rc=0
	perl -e 'alarm 20; exec @ARGV' "$HOST" --mode "$a" "$SB/g/bare_$a" >"$SB/out" 2>"$SB/err" || rc=$?
	[ "$rc" = 5 ] || fail "$a without libSystem: rc=$rc, want 5: $(tail -3 "$SB/err")"
done
echo "  ok: x86_64 and i386 match the host for statuses 0, 3, 255; 256, -1 and 70 are refused; without libSystem the raw exit"

mut_host() { # NAME OLD NEW
	local src="$SB/fex_host_$1.cpp" bin="$SB/fex_host_$1"
	python3 -I - "$FEX_DIR/fex_host.cpp" "$src" "$2" "$3" <<'PY'
import pathlib, sys
src, dst, old, new = sys.argv[1:5]
s = pathlib.Path(src).read_text()
assert s.count(old) == 1, f"anchor matched {s.count(old)} times: {old!r}"
pathlib.Path(dst).write_text(s.replace(old, new, 1))
PY
	# shellcheck disable=SC2086
	eval c++ "$FLAGS" -I'"$FEX_DIR"' -I'"$MLDR"' -Wno-unused-parameter -fno-color-diagnostics \
		-o '"$bin"' '"$src"' '"$HOST_OUT/macho_map.o"' '"$HOST_OUT/gmem.o"' \
		'"$HOST_OUT/binder.o"' '"$HOST_OUT/guest_sys.o"' $LIBS 2>"$bin.log" || { cat "$bin.log"; exit 6; }
	codesign -s - -f "$bin" 2>/dev/null
}
host_ref 3
mut_host raw_exit 'if (libc_exit) {' 'if (false) {'
for a in x86_64 i386; do
	run "$SB/fex_host_raw_exit" "$a" 3
	{ [ "$rc" = 3 ] && ! cmp -s "$SB/out" "$SB/ref.out"; } || fail "mutation raw_exit ($a) not caught: rc=$rc out='$(cat "$SB/out")'"
	echo "  ok: mutation 'raw_exit' caught ($a: out='$(cat "$SB/out")')"
done
mut_host misaligned64 '{0x48, 0x83, 0xe4, 0xf0, ' '{0x48, 0x83, 0xec, 0x08, '
mut_host misaligned32 '{0x83, 0xe4, 0xf0, 0x83, 0xec, 0x0c, ' '{0x83, 0xe4, 0xf0, 0x83, 0xec, 0x08, '
for pair in x86_64:misaligned64 i386:misaligned32; do
	a="${pair%:*}" m="${pair#*:}"
	run "$SB/fex_host_$m" "$a" 3
	grep -q 'atexit2 aligned=0' "$SB/out" || fail "mutation $m not caught: rc=$rc out='$(cat "$SB/out")'"
	echo "  ok: mutation '$m' caught"
done
echo "fex_return OK"
