#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the application heap fixture (fixture_heap.h) through the installed LaunchCFMApp on both ppc cores, with the partition that the user's
# setting gives (ClassicPartition), one that the 'SIZE' resource gives, the default of a program without one, and the setting that turns the
# heap off. Needs a Darling with ppc in DARLING_EMU_GUESTS and the `darling` command on PATH (DPREFIX set).
#
#   check_heap_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
mkdir -p "$OUT"
"$MAKE" heap "$OUT/heap.pef"
GUEST="/Volumes/SystemRoot$OUT/heap.pef"
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
fail=0

run() { # name, core, extra environment...
	local name=$1 core=$2
	shift 2
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" $LAUNCH "$GUEST" </dev/null > "$OUT/$name.bin" 2> "$OUT/$name.err"
}

check() { # name, partition in bytes, all|size
	python3 -I - "$OUT/$1.bin" "$2" "$3" <<'PY'
import struct, sys
names = ("free0 h1 e1 free1 p1 h2 a2 big ebig e2 s1 a2b maxblock free2 purge_total purge_contig emax limit elimit limit2 free3 big2 "
	"tail_at tail free4 temp temperr free5 etemp copy ecopy scopy free6 ectable free7 reserve thunk free8 h3 need egrow sgrow calls saved "
	"huge ehuge sys free9 tick_thunk ticks tick_failed free10 free11 nested enested adst na nb seen lastsize last").split()
d = open(sys.argv[1], "rb").read()
if len(d) < 4 * len(names):
	print("short output: %d bytes" % len(d)); sys.exit(1)
w = dict(zip(names, struct.unpack(">%dI" % len(names), d[:4 * len(names)])))
size = int(sys.argv[2])
err = lambda name: w[name] & 0xFFFF
full = 0xFF94  # memFullErr, -108
checks = [("FreeMem of the empty heap is the partition less its own bookkeeping", size - 4096 < w["free0"] <= size)]
if sys.argv[3] == "all":
	checks += [
		("NewHandle succeeds, noErr", w["h1"] != 0 and err("e1") == 0),
		("FreeMem goes down by the block", 100000 <= w["free0"] - w["free1"] <= 101000),  # the block, and master pointers
		("NewPtr and a second handle succeed", w["p1"] != 0 and w["h2"] != 0 and w["a2"] != 0),
		("a request larger than the heap gives nil and memFullErr", w["big"] == 0 and err("ebig") == full),
		("SetHandleSize grows a handle", err("e2") == 0 and w["s1"] == 300000),
		("a locked handle stays where it is", w["a2b"] == w["a2"]),
		("MaxBlock is at most FreeMem", 0 < w["maxblock"] <= w["free2"]),
		("PurgeSpace agrees with FreeMem and MaxBlock", w["purge_total"] == w["free2"] and 0 < w["purge_contig"] <= w["purge_total"]),
		("MaxApplZone is noErr", err("emax") == 0),
		("SetApplLimit takes 4 MiB of the headroom", err("elimit") == 0 and w["limit2"] == w["limit"] + (4 << 20)),
		("FreeMem has the headroom taken", w["free3"] - w["free2"] == 4 << 20),
		("a block of 5 MiB fits then", w["big2"] != 0),
		("memory past the heap's end is readable and zero", w["tail"] == 0),
		("a read past a block's end reaches the block that follows", 0 < w["nb"] - w["na"] <= 252 and w["seen"] == 0x1234ABCD),
		("the last block, which ends where the heap does, can be read past its end", w["last"] != 0 and 0 <= w["limit2"] - (w["last"] + w["lastsize"]) <= 64),
		("temporary memory is outside the heap", w["temp"] != 0 and w["free5"] == w["free4"] and err("etemp") == 0),
		("HandToHand copies into the heap", err("ecopy") == 0 and w["copy"] != w["h2"] and w["scopy"] == 1000),
		("the copy's block is free again", w["free6"] == w["free4"]),
		("DisposeCTable gives the program's handle back to the heap", err("ectable") == 0 and w["free7"] - w["free6"] >= 300000),
		("NewRoutineDescriptor made the grow-zone function", w["thunk"] != 0),
		("the grow-zone function makes room for a handle that grows", err("egrow") == 0 and w["sgrow"] == w["need"]),
		("GZSaveHnd is the handle that grows", w["saved"] == w["h3"]),
		("with nothing left to give, nil and memFullErr", w["huge"] == 0 and err("ehuge") == full and w["calls"] == 2),
		("a request of the grow-zone function that does not fit fails at once", w["nested"] == 0 and err("enested") == full),
		("NewPtrSys succeeds outside the heap", w["sys"] != 0),
		("a Time Manager task allocates and disposes while the program does", w["ticks"] >= 200 and w["tick_failed"] == 0),
		("and both leave the heap as free as before", w["free11"] == w["free10"]),
		("all disposed, the heap is as free as at the start and the headroom", w["free9"] - w["free0"] >= (4 << 20) - 4096),
	]
bad = 0
for what, ok in checks:
	if not ok:
		print("FAIL: " + what); bad += 1
if bad:
	print(w)
sys.exit(1 if bad else 0)
PY
}

result() { # label, status
	if [ "$2" = 0 ]; then echo "PASS: $1"; else echo "FAIL: $1"; fail=1; fi
}

setting() { # kilobytes, or nothing to remove it
	if [ -n "$1" ]; then darling shell defaults write org.darlinghq.classic ClassicPartition -dict-add "$GUEST" -int "$1" </dev/null
	else darling shell defaults delete org.darlinghq.classic ClassicPartition </dev/null 2>/dev/null || true; fi
}

# a resource fork with 'SIZE' resources, given as ID SIZE pairs: preferred and minimum size
fork() {
	python3 -I -c 'import struct,sys
pairs = [(int(sys.argv[i]), int(sys.argv[i + 1])) for i in range(1, len(sys.argv), 2)]
data = b"".join(struct.pack(">IHII", 10, 0, size, size) for _, size in pairs)
header = struct.pack(">IIII", 256, 256 + len(data), len(data), 28 + 10 + 12 * len(pairs))
types = struct.pack(">H4sHH", 0, b"SIZE", len(pairs) - 1, 10)
refs = b"".join(struct.pack(">hhBBHI", ident, -1, 0, 0, 14 * i, 0) for i, (ident, _) in enumerate(pairs))
resmap = header + bytes(8) + struct.pack(">HH", 28, 28 + 10 + 12 * len(pairs)) + types + refs
sys.stdout.write((header + bytes(240) + data + resmap).hex())' "$@"
}

for core in interpreter jit; do
	setting 4096
	st=0; run setting_$core $core "$@" || st=$?
	[ $st = 0 ] && { check setting_$core $((4096 * 1024)) all || st=1; }
	result "$core: the heap of the user's setting" $st
	setting ""
	darling shell xattr -wx com.apple.ResourceFork "$(fork -1 $((6 << 20)))" "$GUEST" </dev/null
	st=0; run size_$core $core "$@" || st=$?
	[ $st = 0 ] && { check size_$core $((6 << 20)) size || st=1; }
	result "$core: the heap of the 'SIZE' resource" $st
	darling shell xattr -wx com.apple.ResourceFork "$(fork -1 $((6 << 20)) 0 $((8 << 20)))" "$GUEST" </dev/null
	st=0; run size0_$core $core "$@" || st=$?
	[ $st = 0 ] && { check size0_$core $((8 << 20)) size || st=1; }
	result "$core: 'SIZE' 0, the size the user set, before 'SIZE' -1" $st
	darling shell xattr -d com.apple.ResourceFork "$GUEST" </dev/null
	st=0; run default_$core $core "$@" || st=$?
	[ $st = 0 ] && { check default_$core $((32 << 20)) size || st=1; }
	result "$core: the default heap without a 'SIZE' resource" $st
done
exit $fail
