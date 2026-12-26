#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# The session manager remembers the volume and mute the user gives a program's stream. Three guest programs, copies of
# hal_play under two names and in an application bundle, play in a session started by `session.sh start <dir> audio`:
# each has streams of its own name (and bundle identifier), a mute lasts when the program runs again, and it does not
# reach the other programs.
#   stream_identity.sh <session dir> <hal_play binary, a path on the host> [pulse]
# With `pulse`, CoreAudio uses its PulseAudio backend, on the pulse server of the session.
set -u
dir=$(realpath "${1:?usage: stream_identity.sh <session dir> <hal_play binary> [pulse]}")
program=${2:?usage: stream_identity.sh <session dir> <hal_play binary> [pulse]}
backend=${3:-native}
export XDG_RUNTIME_DIR=$dir DBUS_SESSION_BUS_ADDRESS=unix:path=$dir/bus
environment=(XDG_RUNTIME_DIR="$dir" DBUS_SESSION_BUS_ADDRESS="$DBUS_SESSION_BUS_ADDRESS")
[ "$backend" = pulse ] && environment+=(PIPEWIRE_REMOTE=no-such-server)
rc=0

app=$dir/Bundled.app/Contents
mkdir -p "$app/MacOS"
cp "$program" "$dir/identity-one"; cp "$program" "$dir/identity-two"; cp "$program" "$app/MacOS/bundled"
cat > "$app/Info.plist" <<X
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>bundled</string><key>CFBundleName</key><string>Bundled Tone</string>
<key>CFBundleIdentifier</key><string>org.darlinghq.test.bundled</string><key>CFBundlePackageType</key><string>APPL</string>
</dict></plist>
X

# prints "<id>|<application.name>|<application.id>|<media.role>|<mute>" of the output stream, once there is one
stream() {
	pw-dump 2>/dev/null | python3 -I -c '
import json, sys
for o in json.load(sys.stdin):
    info = o.get("info") or {}
    p = info.get("props") or {}
    values = (info.get("params") or {}).get("Props")
    if p.get("media.class") == "Stream/Output/Audio" and values and info.get("state") == "running":
        print(o["id"], *(p.get(k, "") for k in ("application.name", "application.id", "media.role")), values[0].get("mute"), sep="|")'
}

# play <path below the session dir> <expected name|id|role|mute> [mute]: with `mute`, mutes the stream at the end
play() {
	darling shell env "${environment[@]}" "/Volumes/SystemRoot$dir/$1" > "$dir/identity.out" 2>&1 < /dev/null &
	local guest=$! found= i
	for i in $(seq 100); do
		found=$(stream); [ -n "$found" ] && break
		sleep 0.1
	done
	sleep 0.3 # the session manager restores the mute when it sees the stream
	found=$(stream)
	if [ "${found#*|}" = "$2" ]; then echo "PASS: $1: ${found#*|}"; else echo "FAIL: $1: ${found#*|}, not $2"; rc=1; fi
	[ "${3:-}" = mute ] && wpctl set-mute "${found%%|*}" 1 2>/dev/null
	wait $guest || { echo "FAIL: $1 exited with $?"; cat "$dir/identity.out"; rc=1; }
	sleep 1
}

play identity-one "identity-one|||False" mute
play identity-two "identity-two|||False"
play Bundled.app/Contents/MacOS/bundled "Bundled Tone|org.darlinghq.test.bundled||False"
play identity-one "identity-one|||True"
exit $rc
