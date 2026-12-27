#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Offline dmac front end test: recording stub engines at the real engine paths, no emulator needed.
# Env: DMAC (binary, default built by build.sh), OUT.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dmac}/argv"
. "$REPO/src/startup/mldr/macos/host/host_arch.sh"
MK="$REPO/src/startup/mldr/emu"
DMAC="${DMAC:-$("$REPO/src/startup/mldr/macos/dmac/build.sh" | tail -1)}"
mkdir -p "$OUT/eng/dyld/out/test" "$OUT/eng/fex" "$OUT/eng/ppc/build" "$OUT/g"
G="$OUT/g"; E="$OUT/eng"; bad=0
for p in "$E/dyld/out/test/launch" "$E/fex/fex_host" "$E/ppc/build/ppcg_host"; do
	printf '#!/bin/sh\necho $$ > "$STUB_DIR/pid"\nprintf "%%s\\n" "$0" "$@" > "$STUB_DIR/argv"\nexit "${STUB_RC:-0}"\n' > "$p"; chmod +x "$p"
done
: > "$E/dyld/out/test/dyld"
python3 -I "$MK/fex/macos/mkguest.py" "$G/x64" --format x86_64
python3 -I "$MK/fex/macos/mkguest.py" "$G/i386" --format i386
python3 -I "$MK/ppc/macos/mkguest.py" "$G/ppc"
python3 -I - "$G" <<'PY'
import struct, sys
g = sys.argv[1]
hdr = lambda ct: struct.pack("<8I", 0xfeedfacf, ct, 0, 2, 0, 0, 0, 0)
open(g + "/arm64", "wb").write(hdr(0x0100000c))
ppc = struct.pack(">8I", 0xfeedface, 18, 0, 2, 0, 0, 0, 0)
def fat(name, rows):
	b = struct.pack(">II", 0xcafebabe, 2) + b"".join(struct.pack(">5I", c, 0, o, len(d), 14) for c, o, d in rows)
	for c, o, d in rows: b = b.ljust(o, b"\0") + d
	open(g + name, "wb").write(b)
fat("/fat", [(0x0100000c, 0x8000, hdr(0x0100000c)), (0x01000007, 0xc000, hdr(0x01000007))])
fat("/fat-arm64-ppc", [(0x0100000c, 0xc000, hdr(0x0100000c)), (18, 0x10000, ppc)])
fat("/fat-arm64", [(0x0100000c, 0x8000, hdr(0x0100000c))])
fat("/fat-arm64-i386", [(0x0100000c, 0x8000, hdr(0x0100000c)), (7, 0xc000, struct.pack("<8I", 0xfeedface, 7, 0, 2, 0, 0, 0, 0))])
open(g + "/m68k", "wb").write(struct.pack(">7I", 0xfeedface, 6, 0, 2, 0, 0, 0))
open(g + "/ppc64", "wb").write(struct.pack(">8I", 0xfeedfacf, 0x01000012, 0, 2, 0, 0, 0, 0))
b = bytearray(open(g + "/fat", "rb").read()); b[0x14:0x18] = struct.pack(">I", 16)
open(g + "/shortslice", "wb").write(bytes(b))
open(g + "/trunc", "wb").write(hdr(0x0100000c)[:20])
b = bytearray(open(g + "/fat", "rb").read()); b[0x8004:0x8008] = struct.pack("<I", 0x01000007)
open(g + "/mismatch", "wb").write(bytes(b))
b = struct.pack(">II", 0xcafebabe, 2) + struct.pack(">5I", 6, 0, 0x1000, 28, 12) + struct.pack(">5I", 0x01000012, 0, 0x2000, 32, 12)
open(g + "/norun", "wb").write(b.ljust(0x2020, b"\0"))
PY
export STUB_DIR="$OUT"
# run NAME WANT_RC WANT_ARGV_LINES(|-joined, empty = none recorded) ARGS...
run() {
	local name="$1" want="$2" args="$3"; shift 3
	rm -f "$OUT/argv" "$OUT/pid"
	STUB_RC="${RC:-0}" bash -c 'echo $$ > "$STUB_DIR/dmacpid"; exec "$@"' x "$DMAC" run --engines "$E" "$@" > "$OUT/stdout" 2> "$OUT/stderr"
	local rc=$? got=""
	[ -f "$OUT/argv" ] && got="$(sed '1s|.*/||' "$OUT/argv" | paste -sd'|' -)"
	if [ "$rc" = "$want" ] && [ "$got" = "$args" ]; then echo "ok: $name"; else echo "FAIL: $name (rc=$rc want $want, argv '$got' want '$args')"; bad=1; fi
}
neg() { # NAME CODE MSG ARGS...
	local name="$1" code="$2" msg="$3"; shift 3
	"$DMAC" run --engines "$E" "$@" > /dev/null 2> "$OUT/stderr"; local rc=$?
	if [ "$rc" = "$code" ] && grep -q "^dmac: .*$msg" "$OUT/stderr"; then echo "ok: $name (exit $code)"; else echo "FAIL: $name rc=$rc want $code msg '$msg': $(cat "$OUT/stderr")"; bad=1; fi
}
L="$E/dyld/out/test/dyld"
# what a missing engine's message says: the build command, or on an x86_64 host that no script builds it there
built() { [ "$HOST_ARCH" = x86_64 ] && echo "no script builds it on this x86_64 host yet)" || echo "build it with $1"; }
# N: a guest of the host's own arch; M: one that needs an emulator host, MV its engine argv, ME that engine
if [ "$HOST_ARCH" = x86_64 ]; then N="$G/x64"; M="$G/ppc"; MV="ppcg_host"; ME="$E/ppc/build/ppcg_host"
else N="$G/arm64"; M="$G/x64"; MV="fex_host|--mode|x86_64"; ME="$E/fex/fex_host"; fi
run "a native guest goes to launch with dyld" 0 "launch|$L|$N|a|b" "$N" a b
run "native --root" 0 "launch|--root|/r|$L|$N" --root /r "$N"
run "native --vchroot comes before dyld" 0 "launch|--root|/r|--vchroot|$L|$N|--vchroot" --root /r --vchroot "$N" --vchroot
run "--vchroot before --root, twice" 0 "launch|--root|/r|--vchroot|$L|$N" --vchroot --root /r --vchroot "$N"
run "fat prefers the native slice" 0 "launch|$L|$G/fat" "$G/fat"
if [ "$HOST_ARCH" != x86_64 ]; then
run "--arch x86_64 forces the x86_64 slice" 0 "fex_host|--mode|x86_64|$G/fat" --arch x86_64 "$G/fat"
run "x86_64 mode" 0 "fex_host|--mode|x86_64|$G/x64" "$G/x64"
run "i386 mode" 0 "fex_host|--mode|i386|$G/i386" "$G/i386"
run "x86_64 forwards --libsystem and --alarm" 0 "fex_host|--mode|x86_64|--libsystem|/l.dylib|--alarm|5|$G/x64" --libsystem /l.dylib --alarm 5 "$G/x64"
else
none="no engine runs arm64 programs on this x86_64 host yet"
neg "x86_64 host: arm64 guest" 67 "$none\$" "$G/arm64"
neg "x86_64 host: --arch arm64" 67 "$none\$" --arch arm64 "$G/fat"
neg "x86_64 host: fat with a slice that has an engine" 67 "$none (--arch ppc picks its ppc slice)\$" "$G/fat-arm64-ppc"
neg "x86_64 host: fat arm64 only" 67 "$none\$" "$G/fat-arm64"
neg "x86_64 host: fat arm64+i386" 67 "$none\$" "$G/fat-arm64-i386"
neg "x86_64 host: i386 guest" 67 "no engine runs i386 programs on this x86_64 host yet\$" "$G/i386"
fi
run "--arch ppc forces the ppc slice" 0 "ppcg_host|$G/fat-arm64-ppc" --arch ppc "$G/fat-arm64-ppc"
run "ppc forwards --libsystem and --alarm" 0 "ppcg_host|--libsystem|/l|--alarm|5|$G/ppc" --libsystem /l --alarm 5 "$G/ppc"
run "ppc goes to ppcg_host" 0 "ppcg_host|--libsystem|/l|$G/ppc" --libsystem /l "$G/ppc"
run "one --dylib" 0 "$MV|--dylib|/g/a=/h/a|$M" --dylib /g/a=/h/a "$M"
run "several --dylib keep their order around the other options" 0 "$MV|--libsystem|/l|--dylib|/g/b=/h/b|--dylib|/g/a=/h/a|--dylib|/g/c=/h/c|--alarm|5|$M|--dylib|x" \
	--dylib /g/b=/h/b --alarm 5 --dylib /g/a=/h/a --libsystem /l --dylib /g/c=/h/c "$M" --dylib x
run "a --dylib spec is the engine's to check" 0 "$MV|--dylib||--dylib|--root|--dylib|a b=c=d|$M" --dylib "" --dylib --root --dylib "a b=c=d" "$M"
many=(); manyv=""; for k in $(seq 1 40); do many+=(--dylib "/g/$k=/h/$k"); manyv="$manyv|--dylib|/g/$k=/h/$k"; done
run "40 --dylib" 0 "$MV$manyv|$M|x" "${many[@]}" "$M" x
run "guest args verbatim" 0 "$MV|$M|a b||--x|--|-n" "$M" "a b" "" --x -- -n
RC=3; run "status 3 unchanged" 3 "$MV|$M" "$M"
RC=70; run "status 70 unchanged" 70 "$MV|$M" "$M"
RC=137; run "status 137 unchanged" 137 "ppcg_host|$G/ppc" "$G/ppc"; unset RC
[ "$(cat "$OUT/dmacpid")" = "$(cat "$OUT/pid")" ] && echo "ok: same PID after exec" || { echo "FAIL: engine PID differs from dmac PID"; bad=1; }
rm -f "$OUT/argv"
"$DMAC" run --engines "$E" --print-engine "$M" x > "$OUT/stdout" 2>&1; rc=$?
if [ ! -e "$OUT/argv" ] && grep -qx "arg $ME" "$OUT/stdout" && grep -q "10 s" "$OUT/stdout" && [ "$rc" = 0 ]; then echo "ok: --print-engine runs nothing"; else echo "FAIL: --print-engine"; bad=1; fi
neg "fat with no runnable slice" 65 "no runnable slice" "$G/norun"
neg "68k" 65 "68k (cputype 6) is not supported" "$G/m68k"
neg "ppc64" 65 "ppc64 (cputype 0x1000012) is not supported" "$G/ppc64"
neg "truncated header" 66 "truncated" "$G/trunc"
neg "slice header disagrees with row" 66 "not a valid" --arch arm64 "$G/mismatch"
neg "slice shorter than its header" 66 "truncated Mach-O header: 16 bytes" --arch arm64 "$G/shortslice"
neg "--arch forces a missing slice" 65 "no runnable slice for --arch ppc" --arch ppc "$G/fat"
neg "--libsystem on a native guest" 64 "--libsystem is not accepted for a native ($HOST_ARCH)" --libsystem /x "$N"
neg "--alarm on a native guest" 64 "--alarm is not accepted for a native ($HOST_ARCH)" --alarm 3 "$N"
neg "--dylib on a native guest" 64 "--dylib is not accepted for a native ($HOST_ARCH)" --dylib /g=/h "$N"
neg "--dylib without a value" 64 "--dylib needs a value" --dylib /g=/h --dylib
neg "--vchroot without --root" 64 "--vchroot needs --root" --vchroot "$N"
neg "--vchroot on an emulated guest" 64 "--vchroot is only accepted for a native ($HOST_ARCH)" --vchroot "$M"
neg "--root on an emulated guest" 64 "--root is only accepted for a native ($HOST_ARCH)" --root /r "$M"
neg "PROG starting with --" 64 "unknown option" --weird
neg "no PROG" 64 "missing PROG"
neg "missing PROG file" 68 "$OUT/nope" "$OUT/nope"
mv "$E/ppc/build/ppcg_host" "$E/ppc/build/ppcg_host.off"
neg "engine not found names path and build command" 67 "ppcg_host not found ($(built "PPC_EXTRA_TARGETS=ppcg_host BUILD_ONLY=1 src/startup/mldr/emu/ppc/macos/run.sh")" "$G/ppc"
mv "$E/ppc/build/ppcg_host.off" "$E/ppc/build/ppcg_host"
mv "$E/dyld/out/test/dyld" "$E/dyld/out/test/dyld.off"
neg "dyld not found" 67 "dyld .*dyld not found ($(built src/startup/mldr/macos/dyld-port/run.sh)" "$N"
mv "$E/dyld/out/test/dyld.off" "$E/dyld/out/test/dyld"
chmod -x "$ME"; neg "engine without exec permission" 69 "exec" "$M"; chmod +x "$ME"
exit $bad
