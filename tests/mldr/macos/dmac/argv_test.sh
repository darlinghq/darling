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
# The stub tools are shell scripts: dmac checks the Mach-O slices of an engine file and lets a file that is not Mach-O through
# (the kernel runs a script). The guest dyld is mapped by the launcher, so its stub is a real Mach-O header of the host's arch.
stub() { printf '#!/bin/sh\necho $$ > "$STUB_DIR/pid"\nprintf "%%s\\n" "$0" "$@" > "$STUB_DIR/argv"\nexit "${STUB_RC:-0}"\n' > "$1"; chmod +x "$1"; }
for p in "$E/dyld/out/test/launch" "$E/fex/fex_host" "$E/ppc/build/ppcg_host"; do stub "$p"; done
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
fat("/fat-x64-ppc", [(0x01000007, 0x8000, hdr(0x01000007)), (18, 0x10000, ppc)])
fat("/fat-badrow-arm64", [(0x0100000c, 0x8100, hdr(0x0100000c)), (0x01000007, 0xc000, hdr(0x01000007))])
fat("/fat-badrow-x64", [(0x0100000c, 0x8000, hdr(0x0100000c)), (0x01000007, 0xc080, hdr(0x01000007))])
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
# HOSTF: a Mach-O of this host's arch, OTHERF one of the other arch, OTHERFAT a fat file without this host's arch
for a in arm64 x86_64; do [ "$a" = "$HOST_ARCH" ] || OTHER=$a; done
if [ "$HOST_ARCH" = x86_64 ]; then HOSTF="$G/x64"; OTHERF="$G/arm64"; OTHERFAT="$G/fat-arm64-ppc"
else HOSTF="$G/arm64"; OTHERF="$G/x64"; OTHERFAT="$G/fat-x64-ppc"; fi
OTHERHAS="$OTHER, ppc"
if [ "$HOST_ARCH" = x86_64 ]; then HOSTBAD="$G/fat-badrow-x64"; else HOSTBAD="$G/fat-badrow-arm64"; fi
cp "$HOSTF" "$E/dyld/out/test/dyld"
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
	perl -e 'alarm 20; exec @ARGV' "$DMAC" run --engines "$E" "$@" > /dev/null 2> "$OUT/stderr"; local rc=$?
	if [ "$rc" = 142 ]; then echo "FAIL: $name hung: dmac gave no answer in 20 s"; bad=1
	elif [ "$rc" = "$code" ] && grep -q "^dmac: .*$msg" "$OUT/stderr"; then echo "ok: $name (exit $code)"; else echo "FAIL: $name rc=$rc want $code msg '$msg': $(cat "$OUT/stderr")"; bad=1; fi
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
# --dylib: dmac refuses (64) what both engines refuse (70) and forwards the rest untouched; it never looks for the host file
run "a --dylib spec with odd but valid parts" 0 "$MV|--dylib|/a b=c=d|--dylib|/g/x=--root|--dylib|/=h|--dylib|/g/y=/nope/none|$M" --dylib "/a b=c=d" --dylib /g/x=--root --dylib "/=h" --dylib /g/y=/nope/none "$M"
longest="/$(printf 'a%.0s' $(seq 1 1022))"; toolong="${longest}a" # 1023 and 1024 bytes
run "a guest path of 1023 bytes" 0 "$MV|--dylib|$longest=/h|$M" --dylib "$longest=/h" "$M"
neg "a guest path of 1024 bytes" 64 "guest path is 1024 bytes, the engines take at most 1023" --dylib "$toolong=/h" "$M"
neg "--dylib without '='" 64 "--dylib expects GUEST_PATH=HOST_PATH, got '/g/a'" --dylib /g/a "$M"
neg "--dylib empty" 64 "--dylib expects GUEST_PATH=HOST_PATH, got ''" --dylib "" "$M"
neg "--dylib with an empty guest path" 64 "--dylib guest path is empty" --dylib =/h "$M"
neg "--dylib with a relative guest path" 64 "--dylib guest path must be absolute" --dylib g/a=/h "$M"
neg "--dylib with an empty host path" 64 "--dylib host path is empty" --dylib /g/a= "$M"
neg "a bad --dylib after good ones" 64 "expects GUEST_PATH=HOST_PATH, got 'x'" --dylib /g/a=/h --dylib x --dylib /g/b=/h "$M"
run "a guest path that only starts like another" 0 "$MV|--dylib|/g/a=/h|--dylib|/g/ab=/h|--dylib|/g/a/b=/h|$M" --dylib /g/a=/h --dylib /g/ab=/h --dylib /g/a/b=/h "$M"
run "the same host file under two guest paths" 0 "$MV|--dylib|/g/a=/h|--dylib|/g/b=/h|$M" --dylib /g/a=/h --dylib /g/b=/h "$M"
neg "the same guest path twice" 64 "duplicate --dylib mapping for /g/a" --dylib /g/a=/h/1 --dylib /g/a=/h/1 "$M"
neg "the same guest path with another host file" 64 "duplicate --dylib mapping for /g/a" --dylib /g/a=/h/1 --dylib /g/b=/h/2 --dylib /g/a=/h/3 "$M"
neg "--dylib for the --libsystem path" 64 "which --libsystem already does" --libsystem /l --dylib /usr/lib/libSystem.B.dylib=/h "$M"
neg "--dylib for the --libsystem path, given first" 64 "which --libsystem already does" --dylib /usr/lib/libSystem.B.dylib=/h --libsystem /l "$M"
run "--dylib for another path next to --libsystem" 0 "$MV|--libsystem|/l|--dylib|/usr/lib/libSystem.B.dylib.x=/h|$M" --libsystem /l --dylib /usr/lib/libSystem.B.dylib.x=/h "$M"
many=(); manyv=""; for k in $(seq 1 8); do many+=(--dylib "/g/$k=/h/$k"); manyv="$manyv|--dylib|/g/$k=/h/$k"; done
run "8 --dylib" 0 "$MV$manyv|$M|x" "${many[@]}" "$M" x
neg "9 --dylib" 64 "too many --dylib mappings (the engines take 8, --libsystem counts as one)" "${many[@]}" --dylib /g/9=/h/9 "$M" x
run "7 --dylib and --libsystem" 0 "$MV|--libsystem|/l${manyv%|--dylib|/g/8=/h/8}|$M" --libsystem /l "${many[@]:0:14}" "$M"
neg "8 --dylib and --libsystem" 64 "too many --dylib mappings" --libsystem /l "${many[@]}" "$M"
neg "--dylib limits on a native guest come second" 64 "--dylib is not accepted for a native ($HOST_ARCH)" "${many[@]}" --dylib /g/9=/h "$N"
"$DMAC" run --engines "$E" --print-engine --dylib x "$M" > /dev/null 2>&1; [ $? = 64 ] && echo "ok: --print-engine refuses a bad --dylib too" || { echo "FAIL: --print-engine with a bad --dylib"; bad=1; }
neg "--libsystem with an empty host path" 64 "--libsystem host path is empty" --libsystem "" "$M"
neg "--libsystem with an empty host path next to good --dylib" 64 "--libsystem host path is empty" --dylib /g/a=/h --libsystem "" "$M"
# The limits above are the engines' own. Each engine's source is read on its own (FEX_HOST_SRC, PPCG_HOST_SRC, DMAC_SRC name
# other copies, for the red run that shows a changed engine fails): 8 mappings, a guest path below MACHO_NAME_MAX bytes, absolute, and a host path that is not empty.
engine_limits() { # NAME FILE COUNT_SED: one row per engine
	local name="$1" f="$2" n; n="$(sed -n "$3" "$f" 2> /dev/null)"
	if [ "$n" = 8 ] && grep -q 'glen >= MACHO_NAME_MAX' "$f" && grep -q "guest\[0\] != '/'" "$f" && grep -q '!host\[0\]' "$f"; then
		echo "ok: $name refuses 9 mappings, guest paths of 1024 bytes, relative ones and empty host paths, as dmac does"
	else echo "FAIL: $name: its --dylib limits ($f: mappings '$n') are not the ones dmac knows: update DMAC_DYLIB_MAX and the rows above"; bad=1; fi
}
engine_limits fex_host "${FEX_HOST_SRC:-$MK/fex/macos/fex_host.cpp}" 's/^constexpr size_t kMaxDylibs = \([0-9]*\);.*/\1/p'
engine_limits ppcg_host "${PPCG_HOST_SRC:-$REPO/tests/mldr/macos/ppcguest/ppcg_host.c}" 's/^#define MAX_DYLIBS \([0-9]*\).*/\1/p'
dmacmax="$(sed -n 's/^#define DMAC_DYLIB_MAX \([0-9]*\).*/\1/p' "${DMAC_SRC:-$REPO/src/startup/mldr/macos/dmac}/dmac.c")"
namemax="$(sed -n 's/^#define MACHO_NAME_MAX \([0-9]*\).*/\1/p' "$REPO/src/startup/mldr/macos/macho_map.h")"
if [ "$dmacmax" = 8 ] && [ "$namemax" = 1024 ] && [ "${#longest}" = 1023 ]; then echo "ok: dmac's limits are 8 mappings and 1023 bytes (MACHO_NAME_MAX $namemax)"
else echo "FAIL: dmac's DMAC_DYLIB_MAX '$dmacmax' or MACHO_NAME_MAX '$namemax' is not what the rows above test (8, 1024)"; bad=1; fi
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
neg "--vchroot without --root on an emulated guest" 64 "--vchroot needs --root" --vchroot "$M"
run "--root on an emulated guest" 0 "$MV|--root|/r|$M" --root /r "$M"
run "--root and --vchroot on an emulated guest" 0 "$MV|--root|/r|--vchroot|--libsystem|/l|--dylib|/g=/h|--alarm|3|$M|x" --vchroot --alarm 3 --dylib /g=/h --libsystem /l --root /r "$M" x
run "--root and --vchroot on a ppc guest" 0 "ppcg_host|--root|/r|--vchroot|$G/ppc" --root /r --vchroot "$G/ppc"
neg "--vchroot beside --no-vchroot" 64 "--vchroot and --no-vchroot" --vchroot --no-vchroot --root /r "$N"
# An emulated application never starts on the real folders by mistake: by its bundle, by the program inside, through a link.
A="$OUT/Emu.app"; rm -rf "$OUT/Emu.app" "$OUT/emulink"; mkdir -p "$A/Contents/MacOS"; cp "$M" "$A/Contents/MacOS/prog"; ln -s "$A/Contents/MacOS/prog" "$OUT/emulink"
printf '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>prog</string></dict></plist>' > "$A/Contents/Info.plist"
for p in "$A" "$A/Contents/MacOS/prog" "$OUT/emulink"; do neg "emulated application ${p#"$OUT/"}" 64 "would work on this Mac's own folders" "$p"; done
neg "emulated application with --root alone" 64 "would work on this Mac's own folders" --root "$OUT" "$A"
run "--root and --vchroot start an emulated application" 0 "$MV|--root|$OUT|--vchroot|$A/Contents/MacOS/prog|x" --root "$OUT" --vchroot "$A" x
run "--no-vchroot starts an emulated application" 0 "$MV|$A/Contents/MacOS/prog|x" --no-vchroot "$A" x
neg "PROG starting with --" 64 "unknown option" --weird
neg "no PROG" 64 "missing PROG"
neg "missing PROG file" 68 "$OUT/nope" "$OUT/nope"
mv "$E/ppc/build/ppcg_host" "$E/ppc/build/ppcg_host.off"
neg "engine not found names path and build command" 67 "ppcg_host not found ($(built "PPC_EXTRA_TARGETS=ppcg_host BUILD_ONLY=1 src/startup/mldr/emu/ppc/macos/run.sh")" "$G/ppc"
mv "$E/ppc/build/ppcg_host.off" "$E/ppc/build/ppcg_host"
mv "$E/dyld/out/test/dyld" "$E/dyld/out/test/dyld.off"
neg "dyld not found" 67 "dyld .*dyld not found ($(built src/startup/mldr/macos/dyld-port/run.sh)" "$N"
mv "$E/dyld/out/test/dyld.off" "$E/dyld/out/test/dyld"
# engine files that are not what will run (the stubs are scripts, which pass: every row above)
LT="$E/dyld/out/test/launch"; DY="$L"
swap() { cp "$2" "$1"; } # FILE SRC
swap "$DY" "$OTHERF"; neg "dyld of the other arch" 67 "dyld $DY: contains $OTHER, needs $HOST_ARCH" "$N"
swap "$DY" "$OTHERFAT"; neg "dyld fat without this host's arch" 67 "dyld $DY: contains $OTHERHAS, needs $HOST_ARCH" "$N"
swap "$DY" "$G/ppc"; neg "dyld of a third arch" 67 "dyld $DY: contains ppc, needs $HOST_ARCH" "$N"
swap "$DY" "$G/trunc"; neg "dyld Mach-O header cut short" 67 "dyld $DY: truncated Mach-O header: 20 bytes, needs $HOST_ARCH" "$N"
: > "$DY"; neg "dyld empty" 67 "dyld $DY: not a Mach-O file, needs $HOST_ARCH" "$N"
printf '#!/bin/sh\n' > "$DY"; neg "dyld a script" 67 "dyld $DY: not a Mach-O file, needs $HOST_ARCH" "$N"
swap "$DY" "$HOSTBAD"; neg "dyld fat whose row for this host is defective keeps the reason" 67 "dyld $DY: $HOST_ARCH row: unaligned fat slice, needs $HOST_ARCH" "$N"
chmod 000 "$DY"; neg "dyld that cannot be read" 67 "dyld $DY: Permission denied" "$N"; chmod 644 "$DY"
rm -f "$DY"; mkfifo "$DY"; neg "dyld a FIFO does not hang dmac" 67 "dyld $DY: not a regular file" "$N"; rm -f "$DY"; cp "$HOSTF" "$DY"
swap "$DY" "$G/fat"; run "dyld fat holding this host's arch" 0 "launch|$L|$N" "$N"
swap "$DY" "$HOSTF"; run "dyld of this host's arch" 0 "launch|$L|$N" "$N"
swap "$LT" "$OTHERF"; neg "launch of the other arch" 67 "engine $LT: contains $OTHER, needs $HOST_ARCH" "$N"
swap "$LT" "$G/trunc"; neg "launch Mach-O header cut short" 67 "engine $LT: truncated Mach-O header: 20 bytes, needs $HOST_ARCH" "$N"
swap "$LT" "$HOSTBAD"; neg "launch fat whose row for this host is defective keeps the reason" 67 "engine $LT: $HOST_ARCH row: unaligned fat slice, needs $HOST_ARCH" "$N"
: > "$LT"; neg "launch empty" 67 "engine $LT: neither a Mach-O file nor a #! script, needs $HOST_ARCH" "$N"
printf '\177ELF' > "$LT"; neg "launch an ELF file" 67 "engine $LT: neither a Mach-O file nor a #! script" "$N"
# a header-only Mach-O passes the check and then cannot run (exec fails, or the kernel kills it): anything but 67 and a "needs" message
passes() { # NAME ARGS...
	local name="$1"; shift
	local rc; rc="$(bash -c '"$@" > /dev/null 2> "$0"; echo $?' "$OUT/stderr" perl -e 'alarm 20; exec @ARGV' "$DMAC" run --engines "$E" "$@" 2> /dev/null)" # the kernel may kill the fake engine
	if [ "$rc" = 142 ]; then echo "FAIL: $name hung: dmac gave no answer in 20 s"; bad=1
	elif [ "$rc" != 67 ] && ! grep -q "^dmac: .*needs" "$OUT/stderr"; then echo "ok: $name (rc $rc)"; else echo "FAIL: $name rc=$rc: $(cat "$OUT/stderr")"; bad=1; fi
}
swap "$LT" "$G/fat"; passes "launch fat holding this host's arch" "$N"
swap "$LT" "$HOSTF"; passes "launch of this host's arch" "$N"
chmod 111 "$LT"; passes "launch that may be executed but not read is left to execv" "$N"; chmod 755 "$LT"
rm -f "$LT"; mkfifo "$LT"; passes "launch a FIFO does not hang dmac" "$N"; rm -f "$LT"; stub "$LT"
swap "$ME" "$OTHERF"; neg "emulator host of the other arch" 67 "engine $ME: contains $OTHER, needs $HOST_ARCH" "$M"
swap "$ME" "$OTHERFAT"; neg "emulator host fat without this host's arch" 67 "engine $ME: contains $OTHERHAS, needs $HOST_ARCH" "$M"
swap "$ME" "$HOSTF"; passes "emulator host of this host's arch" "$M"; stub "$ME"
chmod -x "$ME"; neg "engine without exec permission" 69 "exec" "$M"; chmod +x "$ME"
exit $bad
