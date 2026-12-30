#!/bin/bash
# Copyright (C) 2026 Darling contributors
#
# launchctl runs every command that it reads from its standard input in one process. A load that finds no job must not
# keep the lock of the overrides database, or the next load waits for it forever.
# usage: launchctl-load-twice.sh   (inside the guest)
set -u
umask 022 # launchctl refuses files that a group may write
work=$(mktemp -d)
label=org.darlinghq.tests.load-twice.$$
plist=$work/job.plist
failures=0
trap 'launchctl unload "$plist" >/dev/null 2>&1; rm -rf "$work"' EXIT

cat > "$plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key><string>$label</string>
	<key>ProgramArguments</key><array><string>/usr/bin/true</string></array>
</dict>
</plist>
PLIST

# run FILE: launchctl with the commands of the file, for at most 10 seconds
run() {
	launchctl < "$1" > "$work/out" 2>&1 &
	local pid=$! i
	for ((i = 0; i < 100; i++)); do
		kill -0 $pid 2>/dev/null || { wait $pid; return; }
		sleep 0.1
	done
	kill -9 $pid; wait $pid 2>/dev/null
	return 1
}

printf 'load %s\nload %s\n' "$work/missing.plist" "$plist" > "$work/load"
run "$work/load" || { echo "FAIL: a load after one that found no job does not return"; failures=1; }
launchctl list "$label" >/dev/null 2>&1 || { echo "FAIL: the second load did not load its job"; failures=1; }

printf 'unload %s\nunload %s\n' "$work/missing.plist" "$plist" > "$work/unload"
run "$work/unload" || { echo "FAIL: an unload after one that found no job does not return"; failures=1; }
launchctl list "$label" >/dev/null 2>&1 && { echo "FAIL: the second unload did not unload its job"; failures=1; }

[ $failures -eq 0 ] && echo "PASS: launchctl-load-twice"
exit $failures
