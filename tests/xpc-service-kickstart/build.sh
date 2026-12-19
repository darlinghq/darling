#!/usr/bin/env bash
# Copyright (C) 2026 Lubos Dolezel
# build.sh <guest-cc.sh> <arch> <output dir>
# Run Kickstart.app/Contents/MacOS/Client with the marker path as its argument.
set -eu

cc=$1
arch=$2
output=$3
here=$(cd -- "$(dirname -- "$0")" && pwd)
app="$output/Kickstart.app"
bundle="$app/Contents/XPCServices/KickstartService.xpc"
marker="/Volumes/SystemRoot$output/service-pids.log"
mkdir -p "$app/Contents/MacOS" "$bundle/Contents/MacOS"
cat > "$app/Contents/Info.plist" <<'INFO'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Client</string>
<key>CFBundleIdentifier</key><string>org.darling.probe.kickstart-client</string>
<key>CFBundlePackageType</key><string>APPL</string>
</dict></plist>
INFO
cat > "$bundle/Contents/Info.plist" <<INFO
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>KickstartService</string>
<key>CFBundleIdentifier</key><string>org.darling.probe.kickstart</string>
<key>CFBundlePackageType</key><string>XPC!</string>
<key>XPCService</key><dict>
<key>ServiceType</key><string>Application</string>
<key>EnvironmentVariables</key><dict>
<key>DARLING_KICKSTART_MARKER</key><string>$marker</string>
</dict>
</dict>
</dict></plist>
INFO
"$cc" -a "$arch" -o "$app/Contents/MacOS/Client" "$here/probe.c"
"$cc" -a "$arch" -o "$bundle/Contents/MacOS/KickstartService" "$here/service.c"
