#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs hal_hotplug against a session started by `session.sh start <dir> audio` and changes the
# server's devices as the program asks:
#   hal_hotplug.sh <session dir> <guest program>
set -u
dir=$(realpath "${1:?usage: hal_hotplug.sh <session dir> <hal_hotplug binary>}")
program=${2:?usage: hal_hotplug.sh <session dir> <hal_hotplug binary>}
export XDG_RUNTIME_DIR=$dir
out=$dir/hal_hotplug.out

sink() {
	pw-cli create-node adapter "{ factory.name=support.null-audio-sink node.name=$1 node.description=\"$2\" media.class=Audio/Sink audio.position=[ FL FR ] object.linger=true }" > /dev/null
}
choose() {
	pw-metadata 0 default.configured.audio.sink "{ \"name\": \"$1\" }" Spa:String:JSON > /dev/null
}
# a sink of its own as the default, so that the one that comes and goes is not chosen by itself
sink pwt-base "PWT base sink"
choose pwt-base
sleep 1
: > "$out"
darling shell env XDG_RUNTIME_DIR="$dir" DBUS_SESSION_BUS_ADDRESS="unix:path=$dir/bus" "$program" > "$out" 2>&1 < /dev/null &
guest=$!
step=0
# darling is setuid root, so kill -0 cannot tell whether it still runs
while [ -n "$(jobs -rp)" ]; do
	line=$(grep '^READY ' "$out" | sed -n "$((step + 1))p")
	if [ -z "$line" ]; then
		sleep 0.2
		continue
	fi
	step=$((step + 1))
	case $line in
		"READY add") sink pwt-hotplug "PWT hotplug sink" ;;
		"READY default") choose pwt-hotplug ;;
		"READY remove")
			choose pwt-base
			pw-cli destroy pwt-hotplug > /dev/null ;;
	esac
done
wait $guest
rc=$?
pw-cli destroy pwt-base > /dev/null
cat "$out"
exit $rc
