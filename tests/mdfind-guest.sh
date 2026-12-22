#!/bin/sh
# Run inside Darling: checks /usr/bin/mdfind with real property lists, which
# the host test cannot (platform.c is CoreFoundation).
set -u
tmp=$(mktemp -d) || exit 2
trap 'rm -r "$tmp"' EXIT
tmp=$(cd "$tmp" && pwd -P)
failures=0

bundle() {
	mkdir -p "$1/Contents"
	printf '<?xml version="1.0" encoding="UTF-8"?>\n<plist version="1.0"><dict><key>CFBundleIdentifier</key><string>%s</string></dict></plist>\n' "$2" > "$1/Contents/Info.plist"
}
bundle "$tmp/good/Xml.app" com.example.xml
bundle "$tmp/good/Binary.app" com.example.binary
plutil -convert binary1 "$tmp/good/Binary.app/Contents/Info.plist" || exit 2
bundle "$tmp/broken/Broken.app" com.example.broken
echo 'not a property list' > "$tmp/broken/Broken.app/Contents/Info.plist"

expect() {
	want_status=$1 want=$2
	shift 2
	got=$(/usr/bin/mdfind "$@")
	status=$?
	if [ "$status" = "$want_status" ] && [ "$got" = "$want" ]; then
		echo "PASS: mdfind $*"
	else
		echo "FAIL: mdfind $*: status $status, output '$got'"
		failures=$((failures + 1))
	fi
}
expect 0 "$tmp/good/Xml.app" -onlyin "$tmp/good" 'kMDItemCFBundleIdentifier == "com.example.xml"'
expect 0 "$tmp/good/Binary.app" -onlyin "$tmp/good" 'kMDItemCFBundleIdentifier == "com.example.binary"'
expect 0 "" -onlyin "$tmp/good" 'kMDItemCFBundleIdentifier == "com.example.none"'
expect 0 0 -onlyin "$tmp/good" -count 'kMDItemCFBundleIdentifier == "com.example.none"'
expect 1 "" -onlyin "$tmp/broken" -count 'kMDItemCFBundleIdentifier == "com.example.broken"'
expect 1 "" -onlyin /Volumes/SystemRoot 'kMDItemCFBundleIdentifier == "com.example.xml"'
expect 2 "" -name Xml

echo "$failures failures"
[ "$failures" = 0 ]
