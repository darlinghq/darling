#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs hal_set_default against a session started by `session.sh start <dir> audio|native`, with two
# sinks and two sources, and checks what the server has as its configured defaults afterwards:
#   hal_set_default.sh <session dir> <guest program>
set -u
dir=$(realpath "${1:?usage: hal_set_default.sh <session dir> <hal_set_default binary>}")
program=${2:?usage: hal_set_default.sh <session dir> <hal_set_default binary>}
export XDG_RUNTIME_DIR=$dir
node() {
	pw-cli create-node adapter "{ factory.name=support.null-audio-sink node.name=$1 node.description=\"$2\" media.class=$3 audio.position=[ FL FR ] object.linger=true }" > /dev/null
}
node pwt-a "PWT a" Audio/Sink
node pwt-b "PWT b" Audio/Sink
node pwt-mic-a "PWT mic a" Audio/Source/Virtual
node pwt-mic-b "PWT mic b" Audio/Source/Virtual
pw-metadata 0 default.configured.audio.sink '{ "name": "pwt-a" }' Spa:String:JSON > /dev/null
pw-metadata 0 default.configured.audio.source '{ "name": "pwt-mic-a" }' Spa:String:JSON > /dev/null
sleep 1
darling shell env XDG_RUNTIME_DIR="$dir" DBUS_SESSION_BUS_ADDRESS="unix:path=$dir/bus" "$program" < /dev/null
rc=$?
# the program leaves output a, system output b and input mic b behind, the system output set last
metadata=$(pw-metadata 0)
for want in "default.configured.audio.sink' value:'{ \"name\": \"pwt-b\" }" "default.configured.audio.source' value:'{ \"name\": \"pwt-mic-b\" }"; do
	if grep -qF "$want" <<< "$metadata"; then echo "PASS: server has $want"; else echo "FAIL: server has not $want"; rc=1; fi
done
for n in pwt-a pwt-b pwt-mic-a pwt-mic-b; do pw-cli destroy $n > /dev/null; done
exit $rc
