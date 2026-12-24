#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Plays the movies with a sound track in the guest, and with a capture script also checks what is heard.
#
#   check_sound.sh <quicktime_sound guest program> <output directory> [capture script]
#
# The capture script (darling-skills, audio-capture-private.sh) records what a command plays through a
# private PulseAudio. Without it the run is silent: no sound server is reached. The launcher is $DARLING,
# or `darling` from PATH when that is unset (DPREFIX set).
set -u
PROGRAM=$(realpath "$1")
OUT=$(realpath -m "$2")
CAPTURE=${3:-}
DIR=$(dirname "$(realpath "$0")")
mkdir -p "$OUT"
fail=0
for kind in edits stereo; do
	python3 -I "$DIR/sound_movie.py" make "$OUT/$kind.mov" $kind || exit 1
	guest=("${DARLING:-darling}" shell "/Volumes/SystemRoot$PROGRAM" "/Volumes/SystemRoot$OUT/$kind.mov" $kind)
	if [ -z "$CAPTURE" ]; then
		PULSE_SERVER=unix:/nonexistent "${guest[@]}" </dev/null || fail=1
	else
		"$CAPTURE" "$OUT/$kind.raw" "${guest[@]}" </dev/null || fail=1
		python3 -I "$DIR/sound_movie.py" check "$OUT/$kind.raw" $kind || fail=1
	fi
done
exit $fail
