#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Offline dmac front end test: recording stub engines at the real engine paths, no emulator needed.
# Env: DMAC (binary, default built by build.sh), OUT.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dmac}/argv"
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
rows = [(0x0100000c, 0x4000, hdr(0x0100000c)), (0x01000007, 0x8000, hdr(0x01000007))]
b = struct.pack(">II", 0xcafebabe, 2) + b"".join(struct.pack(">5I", c, 0, o, len(d), 14) for c, o, d in rows)
b = b.ljust(0x8020, b"\0")
for c, o, d in rows: b = b[:o] + d + b[o + len(d):]
open(g + "/fat", "wb").write(b)
open(g + "/m68k", "wb").write(struct.pack(">7I", 0xfeedface, 6, 0, 2, 0, 0, 0))
open(g + "/ppc64", "wb").write(struct.pack(">8I", 0xfeedfacf, 0x01000012, 0, 2, 0, 0, 0, 0))
b = bytearray(open(g + "/fat", "rb").read()); b[0x14:0x18] = struct.pack(">I", 16)
open(g + "/shortslice", "wb").write(bytes(b))
open(g + "/trunc", "wb").write(hdr(0x0100000c)[:20])
b = bytearray(open(g + "/fat", "rb").read()); b[0x4004:0x4008] = struct.pack("<I", 0x01000007)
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
run "arm64 goes to launch with dyld" 0 "launch|$L|$G/arm64|a|b" "$G/arm64" a b
run "arm64 --root" 0 "launch|--root|/r|$L|$G/arm64" --root /r "$G/arm64"
run "fat prefers arm64" 0 "launch|$L|$G/fat" "$G/fat"
run "--arch x86_64 forces the x86_64 slice" 0 "fex_host|--mode|x86_64|$G/fat" --arch x86_64 "$G/fat"
run "x86_64 mode" 0 "fex_host|--mode|x86_64|$G/x64" "$G/x64"
run "i386 mode" 0 "fex_host|--mode|i386|$G/i386" "$G/i386"
run "x86_64 forwards --libsystem and --alarm" 0 "fex_host|--mode|x86_64|--libsystem|/l.dylib|--alarm|5|$G/x64" --libsystem /l.dylib --alarm 5 "$G/x64"
run "ppc goes to ppcg_host" 0 "ppcg_host|--libsystem|/l|$G/ppc" --libsystem /l "$G/ppc"
run "guest args verbatim" 0 "fex_host|--mode|x86_64|$G/x64|a b||--x|--|-n" "$G/x64" "a b" "" --x -- -n
RC=3; run "status 3 unchanged" 3 "fex_host|--mode|x86_64|$G/x64" "$G/x64"
RC=70; run "status 70 unchanged" 70 "fex_host|--mode|i386|$G/i386" "$G/i386"
RC=137; run "status 137 unchanged" 137 "ppcg_host|$G/ppc" "$G/ppc"; unset RC
[ "$(cat "$OUT/dmacpid")" = "$(cat "$OUT/pid")" ] && echo "ok: same PID after exec" || { echo "FAIL: engine PID differs from dmac PID"; bad=1; }
rm -f "$OUT/argv"
"$DMAC" run --engines "$E" --print-engine "$G/x64" x > "$OUT/stdout" 2>&1; rc=$?
if [ ! -e "$OUT/argv" ] && grep -qx "arg --mode" "$OUT/stdout" && grep -q "10 s" "$OUT/stdout" && [ "$rc" = 0 ]; then echo "ok: --print-engine runs nothing"; else echo "FAIL: --print-engine"; bad=1; fi
neg "fat with no runnable slice" 65 "no runnable slice" "$G/norun"
neg "68k" 65 "68k (cputype 6) is not supported" "$G/m68k"
neg "ppc64" 65 "ppc64 (cputype 0x1000012) is not supported" "$G/ppc64"
neg "truncated header" 66 "truncated" "$G/trunc"
neg "slice header disagrees with row" 66 "not a valid" "$G/mismatch"
neg "slice shorter than its header" 66 "truncated Mach-O header: 16 bytes" "$G/shortslice"
neg "--arch forces a missing slice" 65 "no runnable slice for --arch ppc" --arch ppc "$G/fat"
neg "--libsystem on arm64" 64 "arm64" --libsystem /x "$G/arm64"
neg "--alarm on arm64" 64 "arm64" --alarm 3 "$G/arm64"
neg "--root on x86_64" 64 "--root" --root /r "$G/x64"
neg "PROG starting with --" 64 "unknown option" --weird
neg "no PROG" 64 "missing PROG"
neg "missing PROG file" 68 "$OUT/nope" "$OUT/nope"
mv "$E/ppc/build/ppcg_host" "$E/ppc/build/ppcg_host.off"
neg "engine not found names path and build command" 67 "ppcg_host not found (build it with PPC_EXTRA_TARGETS=ppcg_host BUILD_ONLY=1 src/startup/mldr/emu/ppc/macos/run.sh" "$G/ppc"
mv "$E/ppc/build/ppcg_host.off" "$E/ppc/build/ppcg_host"
mv "$E/dyld/out/test/dyld" "$E/dyld/out/test/dyld.off"
neg "dyld not found" 67 "dyld .*dyld not found (build it with src/startup/mldr/macos/dyld-port/run.sh" "$G/arm64"
mv "$E/dyld/out/test/dyld.off" "$E/dyld/out/test/dyld"
chmod -x "$E/fex/fex_host"; neg "engine without exec permission" 69 "exec" "$G/x64"; chmod +x "$E/fex/fex_host"
exit $bad
