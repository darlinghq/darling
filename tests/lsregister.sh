#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Guest test for the lsregister tool (src/frameworks/CoreServices/src/LaunchServices/lsregister).
# usage: lsregister.sh [lsregister]   (default: the installed tool under
# /System/Library/Frameworks/CoreServices.framework/Versions/Current/Frameworks/LaunchServices.framework/Versions/Current/Support)
#
# Contract (the documented command line of the tool; paths as in macOS):
# - lsregister [-f] [-R] [-v] [-trusted] PATH... registers each bundle through LSRegisterURL and exits 0;
# - -R also registers the application bundles below each PATH, and fails when there are none;
# - -u PATH exits 1 and says that unregistering is not supported;
# - -dump prints one "<path>\t<bundle identifier>\t<package type>" line per registered bundle;
# - an unknown option, no operation, or more than one operation is a usage error (exit 2).
set -u
tool=${1:-/System/Library/Frameworks/CoreServices.framework/Versions/Current/Frameworks/LaunchServices.framework/Versions/Current/Support/lsregister}
work=$(cd "$(mktemp -d)" && pwd -P) || exit 1
failures=0
trap 'rm -rf "$work"' EXIT

check() { if ! "$@"; then echo "FAIL: $*"; failures=$((failures + 1)); fi; }
status_is() { local want=$1; shift; "$@" > "$work/out" 2> "$work/err" < /dev/null; local rc=$?; [ "$rc" = "$want" ] || { echo "  rc=$rc, wanted $want: $*"; return 1; }; }
dump_has() { local d; d=$("$tool" -dump) || return 1; printf '%s\n' "$d" | grep -Fqx "$(printf '%s\t%s\t%s' "$1" "$2" "$3")"; }
dump_lacks() { local d; d=$("$tool" -dump) || return 1; ! printf '%s\n' "$d" | grep -Fq "$1"; }
err_has() { grep -Fq "$1" "$work/err"; }

make_app() { # make_app DIR NAME IDENTIFIER (empty identifier: none)
	mkdir -p "$1/$2.app/Contents/MacOS"
	{
		echo '<?xml version="1.0" encoding="UTF-8"?>'
		echo '<plist version="1.0"><dict>'
		echo "<key>CFBundleExecutable</key><string>$2</string>"
		echo '<key>CFBundlePackageType</key><string>APPL</string>'
		[ -n "$3" ] && echo "<key>CFBundleIdentifier</key><string>$3</string>"
		echo '</dict></plist>'
	} > "$1/$2.app/Contents/Info.plist"
}

id=org.darlinghq.tests.lsregister.$$
make_app "$work" Plain "$id.plain"
make_app "$work" NoIdentifier ""
make_app "$work" Late "$id.late"
make_app "$work/tree/inner" Nested "$id.nested"
make_app "$work/tree" Top "$id.top"
mkdir -p "$work/empty/sub"

# usage errors
check status_is 2 "$tool"
check err_has usage
check status_is 2 "$tool" -bogus
check err_has "unknown option -bogus"
check status_is 2 "$tool" -dump "$work/Plain.app"
check status_is 2 "$tool" -u
check status_is 0 "$tool" -h

# unregistering is not supported
check status_is 1 "$tool" -u "$work/Plain.app"
check err_has "not supported"

# registration
check status_is 1 "$tool" "$work/missing.app"
check status_is 1 "$tool" -f "$work/NoIdentifier.app"
check err_has CFBundleIdentifier
check dump_lacks "$id.plain"
check status_is 0 "$tool" -f -trusted "$work/Plain.app"
check dump_has "$work/Plain.app" "$id.plain" APPL
cd "$work" && check status_is 0 "$tool" -v -f Plain.app
cd /
check grep -Fq "registered $work/Plain.app" "$work/out"

# several paths: a failing one does not stop the others, and the exit status says it failed
check status_is 1 "$tool" "$work/missing.app" "$work/Late.app"
check err_has missing.app
check dump_has "$work/Late.app" "$id.late" APPL

# recursion
check status_is 1 "$tool" -R "$work/empty"
check err_has "no application bundles found"
check status_is 0 "$tool" -f -R "$work/tree/"
check dump_has "$work/tree/Top.app" "$id.top" APPL
check dump_has "$work/tree/inner/Nested.app" "$id.nested" APPL

if [ "$failures" -ne 0 ]; then
	echo "$failures check(s) failed"
	exit 1
fi
echo "PASS"
