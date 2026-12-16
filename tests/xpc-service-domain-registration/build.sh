#!/usr/bin/env bash
# Copyright (C) 2026 Lubos Dolezel
# build.sh <guest-cc.sh> <arch> <output dir>
# Run Client first with no argument, then with the absolute Client.app path.
set -eu

cc=$1
arch=$2
output=$3
here=$(cd -- "$(dirname -- "$0")" && pwd)
app="$output/Client.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/XPCServices"
cat > "$app/Contents/Info.plist" <<'INFO'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Client</string>
<key>CFBundleIdentifier</key><string>org.darling.tests.xpc-siblings</string>
<key>CFBundlePackageType</key><string>APPL</string>
</dict></plist>
INFO
"$cc" -a "$arch" -o "$app/Contents/MacOS/Client" "$here/fixture.c" -fblocks
for name in relay echo; do
    case "$name" in
      relay) mode=RELAY_SERVICE ;;
      echo) mode=ECHO_SERVICE ;;
    esac
    bundle="$app/Contents/XPCServices/$name.xpc"
    mkdir -p "$bundle/Contents/MacOS"
    cat > "$bundle/Contents/Info.plist" <<INFO
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>$name</string>
<key>CFBundleIdentifier</key><string>org.darling.tests.xpc-siblings.$name</string>
<key>CFBundlePackageType</key><string>XPC!</string>
<key>XPCService</key><dict>
<key>ServiceType</key><string>Application</string>
<key>RunLoopType</key><string>dispatch_main</string>
<key>_MultipleInstances</key><true/>
</dict>
</dict></plist>
INFO
    "$cc" -a "$arch" -o "$bundle/Contents/MacOS/$name" "$here/fixture.c" -fblocks -D"$mode"
done
