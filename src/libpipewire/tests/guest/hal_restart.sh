#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs hal_restart against a session started by `session.sh start <dir> audio|native`, restarts the
# session's audio servers and changes the sink's volume as the program asks:
#   hal_restart.sh <session dir> <guest program>
set -u
dir=$(realpath "${1:?usage: hal_restart.sh <session dir> <hal_restart binary>}")
program=${2:?usage: hal_restart.sh <session dir> <hal_restart binary>}
session=$(dirname "$(realpath "$0")")/session.sh
export XDG_RUNTIME_DIR=$dir
out=$dir/hal_restart.out
: > "$out"
darling shell env XDG_RUNTIME_DIR="$dir" DBUS_SESSION_BUS_ADDRESS="unix:path=$dir/bus" "$program" > "$out" 2>&1 < /dev/null &
guest=$!
step=0
while [ -n "$(jobs -rp | grep -x $guest)" ]; do
	line=$(grep '^READY ' "$out" | sed -n "$((step + 1))p")
	if [ -z "$line" ]; then
		sleep 0.2
		continue
	fi
	step=$((step + 1))
	case $line in
		"READY restart") bash "$session" restart-audio "$dir" ;;
		"READY volume") wpctl set-volume @DEFAULT_AUDIO_SINK@ 0.3 ;;
	esac
done
wait $guest
rc=$?
cat "$out"
exit $rc
