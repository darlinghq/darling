#!/usr/bin/env bash
# Copyright (C) 2026 Lubos Dolezel
#
# tests/coreaudio/test_auhal.sh <bin-dir> <arch>
# Runs test_auhal inside Darling against the null sink and source of fixture.sh, which are the defaults while it
# runs and are unloaded afterwards. Needs test_auhal_<arch> in <bin-dir>, built with
#   guest-cc.sh -a <arch> -o <bin-dir>/test_auhal_<arch> tests/coreaudio/test_auhal.c \
#       -framework CoreAudio -framework AudioToolbox -framework AudioUnit -framework CoreFoundation
# The host's default sink and source are put back afterwards. PipeWire's PulseAudio server has no null
# source, so this needs PulseAudio.
set -u
BIN=$(cd "${1:?usage: test_auhal.sh <bin-dir> <arch>}" && pwd)
ARCH=${2:?usage: test_auhal.sh <bin-dir> <arch>}
HERE=$(cd "$(dirname "$0")" && pwd)

OLD_SINK=$(pactl get-default-sink)
OLD_SOURCE=$(pactl get-default-source)
HOLD=
cleanup() {
	[ -z "$HOLD" ] || kill "$HOLD"
	"$HERE/fixture.sh" down
	pactl set-default-sink "$OLD_SINK"
	pactl set-default-source "$OLD_SOURCE"
}
trap cleanup EXIT

"$HERE/fixture.sh" down
"$HERE/fixture.sh" up >/dev/null || exit 1
pactl set-default-sink darling-test-sink
pactl set-default-source darling-test-source

# An idle module-null-sink renders up to two seconds ahead, and a new stream can rewind only a few
# milliseconds of that, so it waits for the rest before it plays at the device rate. A reader with a
# short latency on the monitor keeps the sink rendering in short blocks, as a sound card does.
parec --device=darling-test-sink.monitor --latency-msec=20 --raw > /dev/null &
HOLD=$!
sleep 2.5

timeout -s KILL 120 darling shell "/Volumes/SystemRoot$BIN/test_auhal_$ARCH" </dev/null
status=$?
darling shutdown >/dev/null 2>&1
exit $status
