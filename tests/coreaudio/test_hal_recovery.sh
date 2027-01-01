#!/usr/bin/env bash
# Copyright (C) 2026 Lubos Dolezel
#
# tests/coreaudio/test_hal_recovery.sh <bin-dir> <arch>
# Runs test_hal_recovery inside Darling against a PulseAudio server of its own, which it changes, stops and
# restarts as the program asks. The shared sound server of the host is never contacted. Needs
# test_hal_recovery_<arch> in <bin-dir>, built with
#   guest-cc.sh -a <arch> -o <bin-dir>/test_hal_recovery_<arch> tests/coreaudio/test_hal_recovery.c \
#       -framework CoreAudio -framework AudioToolbox -framework CoreFoundation
# PULSE_ROOT is the root of an extracted pulseaudio package; without it the pulseaudio in PATH is used.
# A running Darling is shut down first, so that the guest sees the server.
set -u
BIN=$(cd "${1:?usage: test_hal_recovery.sh <bin-dir> <arch>}" && pwd)
ARCH=${2:?usage: test_hal_recovery.sh <bin-dir> <arch>}
if [ -n "${PULSE_ROOT:-}" ]; then
	PA_CMD=("$PULSE_ROOT/usr/bin/pulseaudio" --dl-search-path="$PULSE_ROOT/usr/lib/pulseaudio/modules")
	PA_LIBS="$PULSE_ROOT/usr/lib/pulseaudio:$PULSE_ROOT/usr/lib/pulseaudio/modules:$PULSE_ROOT/usr/lib"
else
	PA_CMD=(pulseaudio)
	PA_LIBS=
fi
# pactl cannot end a stream; pacmd can
PACMD=${PULSE_ROOT:+$PULSE_ROOT/usr/bin/}pacmd
D=$(mktemp -d)
mkdir -p "$D/runtime/pulse" "$D/state"
chmod 700 "$D/runtime"
SOCKET=$D/runtime/pulse/native
cat > "$D/default.pa" <<EOF
load-module module-native-protocol-unix socket=$SOCKET auth-anonymous=1
load-module module-cli-protocol-unix socket=$D/runtime/pulse/cli
load-module module-null-sink sink_name=darling-rec-a
load-module module-null-sink sink_name=darling-rec-b
load-module module-remap-source master=darling-rec-a.monitor source_name=darling-rec-mic
set-default-sink darling-rec-a
set-default-source darling-rec-mic
EOF
PA=
TEST=

start_server() {
	env -u DBUS_SESSION_BUS_ADDRESS XDG_RUNTIME_DIR="$D/runtime" PULSE_STATE_PATH="$D/state" \
		LD_LIBRARY_PATH="$PA_LIBS" "${PA_CMD[@]}" -n --daemonize=no --exit-idle-time=-1 -F "$D/default.pa" \
		--log-target=file:"$D/pulse.log" 2>/dev/null &
	PA=$!
	for i in $(seq 100); do ctl info >/dev/null 2>&1 && return; sleep 0.1; done
	echo "private pulseaudio did not start:"
	cat "$D/pulse.log"
	exit 1
}

stop_server() {
	[ -n "$PA" ] || return
	kill -CONT "$PA" 2>/dev/null
	kill "$PA" 2>/dev/null
	wait "$PA" 2>/dev/null
	PA=
}

ctl() {
	pactl -s "unix:$SOCKET" "$@"
}

cmd() {
	LD_LIBRARY_PATH="$PA_LIBS" PULSE_RUNTIME_PATH="$D/runtime/pulse" "$PACMD" "$@" >/dev/null
}

# The newest stream of the kind (sink-inputs or source-outputs)
newest() {
	ctl list short "$1" | tail -n 1 | cut -f 1
}

cleanup() {
	[ -n "$TEST" ] && kill "$TEST" 2>/dev/null
	darling shutdown >/dev/null 2>&1
	stop_server
	rm -rf "$D"
}
trap cleanup EXIT

darling shutdown >/dev/null 2>&1
start_server
XDG_RUNTIME_DIR="$D/runtime" PULSE_SERVER="unix:$SOCKET" timeout -s KILL 300 \
	darling shell "/Volumes/SystemRoot$BIN/test_hal_recovery_$ARCH" </dev/null > "$D/out.txt" 2>&1 &
TEST=$!

done_steps=0
while kill -0 "$TEST" 2>/dev/null; do
	total=$(grep -c '^STEP ' "$D/out.txt" 2>/dev/null)
	if [ "${total:-0}" -le "$done_steps" ]; then
		sleep 0.2
		continue
	fi
	done_steps=$((done_steps + 1))
	step=$(grep '^STEP ' "$D/out.txt" | sed -n "${done_steps}p")
	# let the program get to waiting
	sleep 0.5
	case ${step#STEP } in
		default-b) ctl set-default-sink darling-rec-b ;;
		default-a) ctl set-default-sink darling-rec-a ;;
		move) ctl move-sink-input "$(newest sink-inputs)" darling-rec-b ;;
		suspend) ctl suspend-sink darling-rec-b 1; sleep 1; ctl suspend-sink darling-rec-b 0 ;;
		kill) cmd kill-sink-input "$(newest sink-inputs)" ;;
		kill-input) cmd kill-source-output "$(newest source-outputs)" ;;
		unplug-b) ctl unload-module "$(ctl list short modules | grep 'sink_name=darling-rec-b' | cut -f 1)" ;;
		plug-b) ctl load-module module-null-sink sink_name=darling-rec-b >/dev/null ;;
		freeze) kill -STOP "$PA" ;;
		thaw) kill -CONT "$PA" ;;
		restart) stop_server; sleep 2; start_server ;;
	esac
done
wait "$TEST"
status=$?
TEST=
[ -n "${VERBOSE:-}" ] && cat "$D/out.txt"
grep -h "^FAIL\|^test_hal_recovery: \|PulseAudio" "$D/out.txt"
echo "exit $status, $(grep -c '^PASS' "$D/out.txt") checks passed"
exit $status
