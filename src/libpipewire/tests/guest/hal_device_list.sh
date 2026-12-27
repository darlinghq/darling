#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs hal_device_list against a session started by `session.sh start <dir> audio`, with a
# six-channel sink as the server default, a second stereo sink, a mono source and a duplex node:
#   hal_device_list.sh <session dir> <guest program>
# The channel layout of a node is not part of what the registry lists, so a HAL that reads only the
# registry reports two channels for the six-channel sink.
set -eu
dir=$(realpath "${1:?usage: hal_device_list.sh <session dir> <hal_device_list binary>}")
program=${2:?usage: hal_device_list.sh <session dir> <hal_device_list binary>}
export XDG_RUNTIME_DIR=$dir
pw-cli create-node adapter "{ factory.name=support.null-audio-sink node.name=pwt-surround node.description=\"PWT surround\" media.class=Audio/Sink audio.position=[ FL FR FC LFE RL RR ] object.linger=true }" > /dev/null
pw-cli create-node adapter "{ factory.name=support.null-audio-sink node.name=pwt-mic node.description=\"PWT mic\" media.class=Audio/Source/Virtual audio.position=[ MONO ] object.linger=true }" > /dev/null
pw-cli create-node adapter "{ factory.name=support.null-audio-sink node.name=pwt-duplex node.description=\"PWT duplex\" media.class=Audio/Duplex audio.position=[ FL FR ] object.linger=true }" > /dev/null
# The session manager computes default.audio.sink itself; this is the user's choice.
pw-metadata 0 default.configured.audio.sink {name:pwt-surround} > /dev/null
sleep 1
darling shell env XDG_RUNTIME_DIR="$dir" DBUS_SESSION_BUS_ADDRESS="unix:path=$dir/bus" "$program" pwt-surround 6 pwt-duplex < /dev/null
