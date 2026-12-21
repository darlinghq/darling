#!/usr/bin/env bash
# Copyright (C) 2026 Lubos Dolezel
# build.sh <guest-cc.sh> <arch> <output dir>
# Run Subservices.app/Contents/MacOS/Client.
set -eu

cc=$1
arch=$2
output=$3
here=$(cd -- "$(dirname -- "$0")" && pwd)
app="$output/Subservices.app"
bundle="$app/Contents/XPCServices/echo.xpc"
mkdir -p "$app/Contents/MacOS" "$bundle/Contents/MacOS"
cat > "$app/Contents/Info.plist" <<'INFO'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Client</string>
<key>CFBundleIdentifier</key><string>org.darling.tests.xpc-bundle-subservices</string>
<key>CFBundlePackageType</key><string>APPL</string>
</dict></plist>
INFO
cat > "$bundle/Contents/Info.plist" <<'INFO'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>echo</string>
<key>CFBundleIdentifier</key><string>org.darling.tests.xpc-bundle-subservices.echo</string>
<key>CFBundlePackageType</key><string>XPC!</string>
<key>XPCService</key><dict>
<key>ServiceType</key><string>Application</string>
<key>RunLoopType</key><string>dispatch_main</string>
<key>_MultipleInstances</key><true/>
<key>_AdditionalSubServices</key><dict><key>bootstrap</key><true/></dict>
</dict>
</dict></plist>
INFO
"$cc" -a "$arch" -o "$app/Contents/MacOS/Client" "$here/fixture.c" -fblocks
"$cc" -a "$arch" -o "$bundle/Contents/MacOS/echo" "$here/fixture.c" -fblocks -DECHO_SERVICE
