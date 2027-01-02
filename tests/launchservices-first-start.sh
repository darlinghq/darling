#!/bin/sh
# Copyright (C) 2026 Lubos Dolezel
#
# Items opened as the first thing after the system starts, before launchservicesd has registered the installed
# applications (the registry is removed first): a document still reaches the application that claims its type, a
# folder reaches Finder (there is no host file manager to fall back to here), and a type that no application handles
# fails promptly, also where no daemon answers. Programs that look an application up first of all, or while the
# registry is locked, find it (launchservices_first_lookups, one for each architecture). Uses a prefix of its own.
# Prints PASS or FAIL lines.
# usage: launchservices-first-start.sh [darling [launchservices_first_lookups...]]
darling=${1:-darling}
[ $# = 0 ] || shift
command -v "$darling" >/dev/null 2>&1 || exit 77

work=$(mktemp -d) || exit 2
export DPREFIX="$work/prefix"
# The prefix's overlay work directories belong to root and can stay behind, empty.
trap '"$darling" shutdown >/dev/null 2>&1; rm -rf "$work" 2>/dev/null' EXIT
failures=0

guest() {
	timeout 200 "$darling" shell /bin/sh -c "$1" </dev/null 2>/dev/null
}

check() {
	if [ "$1" = 0 ]; then echo "PASS $2"; else echo "FAIL $2"; failures=1; fi
}

# A document of a type of its own, the application for it, and no registry; then the system is stopped.
prepare() {
	guest 'set -e
		app=/Applications/LSFirstStartTest.app/Contents
		rm -rf /Applications/LSFirstStartTest.app /Users/Shared/lsfs
		mkdir -p $app/MacOS /Users/Shared/lsfs/folder
		printf "#!/bin/sh\n: > /Users/Shared/lsfs/ran\n" > $app/MacOS/run
		chmod +x $app/MacOS/run
		printf "%s" "<?xml version=\"1.0\"?><plist version=\"1.0\"><dict>
			<key>CFBundleIdentifier</key><string>org.darlinghq.tests.lsfirststart</string>
			<key>CFBundlePackageType</key><string>APPL</string><key>CFBundleExecutable</key><string>run</string>
			<key>LSBackgroundOnly</key><true/><key>CFBundleDocumentTypes</key><array><dict>
			<key>CFBundleTypeRole</key><string>Editor</string>
			<key>CFBundleTypeExtensions</key><array><string>lsfirststart</string></array>
			</dict></array></dict></plist>" > $app/Info.plist
		echo x > /Users/Shared/lsfs/document.lsfirststart
		echo x > /Users/Shared/lsfs/document.lsnobodyhandles
		sudo rm -f /private/var/db/launchservices.db /private/var/db/launchservices.db-wal /private/var/db/launchservices.db-shm'
	status=$?
	"$darling" shutdown >/dev/null 2>&1
	if [ $status != 0 ]; then echo "FAIL the prefix cannot be prepared"; exit 1; fi
}

for program in "$@"; do
	prepare
	out=$(guest "/Volumes/SystemRoot$program parallel 2>&1")
	status=$?
	printf '%s\n' "$out" | grep -E 'FAIL|DB Error' | sort | uniq -c
	check $status "lookups made first of all find the application (${program##*/})"
	out=$(guest "sudo launchctl unload /System/Library/LaunchDaemons/com.apple.coreservices.launchservicesd.plist &&
		sudo /Volumes/SystemRoot$program locked 2>&1")
	status=$?
	printf '%s\n' "$out" | grep -E 'FAIL|DB Error' | sort | uniq -c
	check $status "a lookup while the registry is locked waits and finds the application (${program##*/})"
	"$darling" shutdown >/dev/null 2>&1
done

prepare
guest 'open /Users/Shared/lsfs/document.lsfirststart'
check $? "a document opened first of all is opened"
guest 'i=0; while [ ! -e /Users/Shared/lsfs/ran ]; do i=$((i+1)); [ $i -lt 20 ] || exit 1; sleep 1; done'
check $? "its application ran"

prepare
guest 'env -u DBUS_SESSION_BUS_ADDRESS XDG_RUNTIME_DIR=/nonexistent open /Users/Shared/lsfs/folder'
check $? "a folder opened first of all is opened without the host's file manager"

prepare
start=$(date +%s)
guest 'open /Users/Shared/lsfs/document.lsnobodyhandles'
[ $? != 0 ] && [ $(($(date +%s) - start)) -lt 40 ]
check $? "a type no application handles is not opened, first of all"
start=$(date +%s)
guest '! open /Users/Shared/lsfs/document.lsnobodyhandles && ! __LSXPCSERVICENAME=org.darlinghq.tests.none open /Users/Shared/lsfs/document.lsnobodyhandles'
[ $? = 0 ] && [ $(($(date +%s) - start)) -lt 40 ]
check $? "nor later, nor where no daemon answers"

exit $failures
