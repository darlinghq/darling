#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the movie resource fixture (fixture_qtmovie.h) through the installed LaunchCFMApp on both ppc cores: a PEF application opens a
# movie file with OpenMovieFile, loads its movie resource with NewMovieFromFile and plays it to the end. The file, made here, has a
# 'moov' resource with a music ('musi') track whose sample data is in the data fork, and is 0.5 s long. Needs a Darling with ppc in
# DARLING_EMU_GUESTS and the `darling` command on PATH (DPREFIX set).
#
#   check_qtmovie_pef.sh <make_fixture, built from make_fixture.c> <output directory>
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
mkdir -p "$OUT"
"$MAKE" qtmovie "$OUT/qtmovie.pef"
python3 -I - "$OUT/qtm.mov" <<'PY'
import os, struct, sys

def atom(kind, *parts):
    body = b"".join(parts)
    return struct.pack(">I4s", 8 + len(body), kind) + body

def words(*values):
    return struct.pack(">%dI" % len(values), *values)

SCALE, DURATION = 600, 300
mvhd = atom(b"mvhd", words(0, 0, 0, SCALE, DURATION, 0x10000), struct.pack(">H", 0x100), bytes(74))
tkhd = atom(b"tkhd", words(1, 0, 0, 1, 0, DURATION), bytes(60))
mdhd = atom(b"mdhd", words(0, 0, 0, SCALE, DURATION, 0))
hdlr = atom(b"hdlr", words(0), b"mhlrmusi", words(0, 0, 0), b"\0")
dref = atom(b"dref", words(0, 1), atom(b"alis", words(1)))
stbl = atom(b"stbl",
            atom(b"stsd", words(0, 1), atom(b"musi", bytes(6), struct.pack(">H", 1), words(0))),
            atom(b"stts", words(0, 1, 2, DURATION // 2)),
            atom(b"stsc", words(0, 1, 1, 2, 1)),
            atom(b"stsz", words(0, 0, 2, 8, 8)),
            atom(b"stco", words(0, 1, 0)))
moov = atom(b"moov", mvhd, atom(b"trak", tkhd, atom(b"mdia", mdhd, hdlr, atom(b"minf", atom(b"dinf", dref), stbl))))

# resource fork: header, data at 256, map with one type and one resource (ID 128, no name)
data = struct.pack(">I", len(moov)) + moov
header = words(256, 256 + len(data), len(data), 50)
refs = struct.pack(">hHI4x", 128, 0xFFFF, 0)
types = struct.pack(">H4sHH", 0, b"moov", 0, 10)
rmap = header + bytes(8) + struct.pack(">HH", 28, 50) + types + refs
fork = header.ljust(256, b"\0") + data + rmap

with open(sys.argv[1], "wb") as f:
    f.write(bytes(range(16)))
os.setxattr(sys.argv[1], "user.com.apple.ResourceFork", fork)
PY
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 60 darling shell /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/qtmovie.pef" </dev/null > "$OUT/qtmovie_$core.bin" 2> "$OUT/qtmovie_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $? (137 is the timeout: the movie never ended)"; head -3 "$OUT/qtmovie_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/qtmovie_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 64:
    print("expected 64 bytes, got %d" % len(d)); sys.exit(1)
w = struct.unpack(">16I", d)
err = lambda i: w[i] & 0xFFFF
checks = [
    ("EnterMovies", err(0) == 0),
    ("OpenMovieFile with fsCurPerm", err(1) == 0),
    ("NewMovieFromFile", err(2) == 0),
    ("the ID of the first movie resource", w[3] == 128),
    ("duration and time scale", w[4] == 300 and w[5] == 600),
    ("LoadMovieIntoRam", err(6) == 0),
    ("newMovieActive", w[7] & 0xFF == 1),
    ("the volume that was set", w[8] & 0xFFFF == 0x82 and err(9) == 0),
    ("CloseMovieFile", err(10) == 0),
    ("the time advances from 0 to the end", w[11] == 0 and w[12] == 300 and w[13] & 0xFF == 1),
    ("SetMovieActive(false)", w[14] & 0xFF == 0),
    ("DisposeMovie", err(15) == 0),
]
bad = [what for what, ok in checks if not ok]
for what in bad:
    print("FAIL: " + what)
if bad:
    print(" ".join("%x" % v for v in w))
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: the movie resource was loaded and played to its end"
	else echo "FAIL: $core: unexpected output"; fail=1; fi
done
exit $fail
