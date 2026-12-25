#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Plays the movies with a sound track in the guest, and with a capture script also checks what is heard.
#
#   check_sound.sh <quicktime_sound guest program> <output directory> [capture script]
#
# The capture script (darling-skills, audio-capture-private.sh) records what a command plays through a
# private PulseAudio; it has to read the monitor with a short latency, or the start of the sound can be missed
# (see tests/coreaudio/test_start_latency.sh). Without it the run is silent: no sound server is reached. The launcher is $DARLING,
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
# A sound server that accepts the connection and never answers makes opening the output take seconds, which must not
# count as playing time.
if [ -z "$CAPTURE" ]; then
	# libpulse is the host's: the socket is named by its host path, short enough for a socket address.
	hung=$(mktemp -d /tmp/qtsnd.XXXXXX)
	python3 -I -c 'import socket, sys, time
s = socket.socket(socket.AF_UNIX)
s.bind(sys.argv[1])
s.listen(16)
time.sleep(100)' "$hung/native" &
	server=$!
	for i in $(seq 50); do [ -S "$hung/native" ] && break; sleep 0.1; done
	PULSE_SERVER="unix:$hung/native" "${DARLING:-darling}" shell "/Volumes/SystemRoot$PROGRAM" \
		"/Volumes/SystemRoot$OUT/edits.mov" edits </dev/null || fail=1
	kill $server
	rm -f "$hung/native"
	rmdir "$hung"
fi
exit $fail
