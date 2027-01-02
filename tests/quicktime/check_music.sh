#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Plays the movie with a music track in the guest, and with a capture script also checks what is heard.
#
#   check_music.sh <quicktime_music guest program> <output directory> [capture script]
#
# The capture script (darling-skills, audio-capture-private.sh) records what a command plays through a
# private PulseAudio. Without it the run is silent: no sound server is reached. The host needs a
# General MIDI sound font for the music to be heard. The launcher is $DARLING, or `darling` from PATH when
# that is unset (DPREFIX set).
set -u
PROGRAM=$(realpath "$1")
OUT=$(realpath -m "$2")
CAPTURE=${3:-}
DIR=$(dirname "$(realpath "$0")")
mkdir -p "$OUT"
python3 -I "$DIR/music_movie.py" make "$OUT/music.mov" || exit 1
guest=("${DARLING:-darling}" shell "/Volumes/SystemRoot$PROGRAM" "/Volumes/SystemRoot$OUT/music.mov")
fail=0
if [ -z "$CAPTURE" ]; then
	export PULSE_SERVER=unix:/nonexistent
	for mode in play controls; do
		"${guest[@]}" $mode </dev/null || fail=1
	done
else
	for mode in play controls; do
		"$CAPTURE" "$OUT/$mode.raw" "${guest[@]}" $mode </dev/null || fail=1
		python3 -I "$DIR/music_movie.py" check "$OUT/$mode.raw" --mode $mode || fail=1
	done
fi
exit $fail
