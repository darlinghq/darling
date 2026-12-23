#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Plays a movie with a music ('musi') track from a PowerPC program: the movie resource fixture
# (fixture_qtmovie.h) through the installed LaunchCFMApp on both ppc cores, with the movie of
# tests/quicktime/music_movie.py. Needs a Darling with ppc in DARLING_EMU_GUESTS and the `darling`
# command on PATH (DPREFIX set).
#
#   check_qtmusic_pef.sh <make_fixture, built from make_fixture.c> <output directory> [capture script]
#
# With a capture script (darling-skills, audio-capture-private.sh) the music is recorded through a
# private PulseAudio and checked; the host then needs a General MIDI sound font. Without it the run
# is silent and only the movie's time is checked.
set -u
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
CAPTURE=${3:-}
DIR=$(dirname "$(realpath "$0")")
mkdir -p "$OUT"
"$MAKE" qtmovie "$OUT/qtmovie.pef" || exit 1
python3 -I "$DIR/../quicktime/music_movie.py" make "$OUT/qtm.mov" --resource || exit 1
[ -n "$CAPTURE" ] || export PULSE_SERVER=unix:/nonexistent
fail=0
for core in interpreter jit; do
	run=(env DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell
		/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp "/Volumes/SystemRoot$OUT/qtmovie.pef")
	if [ -n "$CAPTURE" ]; then
		"$CAPTURE" "$OUT/$core.raw" sh -c '"$@" </dev/null >"$0"' "$OUT/$core.bin" "${run[@]}" 2> "$OUT/$core.err"
		python3 -I "$DIR/../quicktime/music_movie.py" check "$OUT/$core.raw" || fail=1
	else
		"${run[@]}" </dev/null > "$OUT/$core.bin" 2> "$OUT/$core.err"
	fi
	if python3 -I - "$OUT/$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 64:
    print("expected 64 bytes, got %d" % len(d)); sys.exit(1)
w = struct.unpack(">16I", d)
ok = all(w[i] & 0xFFFF == 0 for i in (0, 1, 2, 6, 10, 15)) and w[4] == 3000 and w[5] == 600 and w[12] == 3000 and w[13] & 0xFF == 1
if not ok:
    print(" ".join("%x" % v for v in w))
sys.exit(0 if ok else 1)
PY
	then echo "PASS: $core: the movie with a music track was played to its end"
	else echo "FAIL: $core: unexpected output"; head -5 "$OUT/$core.err"; fail=1; fi
done
exit $fail
