#!/bin/sh
# Builds src/mdfind/mdfind.c for the host and runs it on a scratch tree.
set -u
here=$(cd "$(dirname "$0")" && pwd)
source=$here/../src/mdfind
[ -f "$source/mdfind.c" ] || { echo "FAIL: there is no mdfind"; exit 1; }
tmp=$(realpath "$(mktemp -d)") || exit 2
trap 'chmod -R u+rwx "$tmp"; rm -r "$tmp"' EXIT

${CC:-cc} -std=gnu11 -O2 -g -Wall -Werror -D_GNU_SOURCE -fsanitize=address,undefined -fno-sanitize-recover=all \
	-DMDFIND_APPLICATIONS="\"$tmp/root/Applications\", \"$tmp/root/System/Applications\"" \
	-DMDFIND_HOST_ROOT="\"$tmp/disk/Volumes/SystemRoot\"" \
	-I"$source" "$source/mdfind.c" "$here/mdfind-host-platform.c" -o "$tmp/mdfind" || exit 2

checks=0 failures=0
note_failure() { failures=$((failures + 1)); echo "FAIL: $*"; }

# what the build installs
for line in "$source/CMakeLists.txt:install(TARGETS mdfind DESTINATION libexec/darling/usr/bin)" \
		"$here/../src/CMakeLists.txt:add_subdirectory(mdfind)"; do
	checks=$((checks + 1))
	grep -qF "${line#*:}" "${line%%:*}" || note_failure "missing in ${line%%:*}: ${line#*:}"
done

# bundle DIRECTORY CONTENT-OF-INFO.PLIST
bundle() { mkdir -p "$1/Contents" && echo "$2" > "$1/Contents/Info.plist"; }
apps=$tmp/root/Applications
bundle "$apps/One.app" id:com.example.one
bundle "$apps/Utilities/Two.app" id:com.example.two
bundle "$apps/One.app/Contents/Helpers/Help.app" id:com.example.help
bundle "$apps/None.app" none
bundle "$tmp/root/System/Applications/Three.app" id:com.example.three
bundle "$tmp/home/Applications/Four.app" id:com.example.four
bundle "$tmp/elsewhere/Five.app" id:com.example.five
mkdir -p "$tmp/linked" "$tmp/beside" "$tmp/file"
ln -s "$tmp/elsewhere/Five.app" "$tmp/linked/Five.app"
ln -s "$tmp/linked/loop" "$tmp/linked/loop"
bundle "$tmp/beside/Six.app" id:com.example.six
ln -s Six.app "$tmp/beside/A-link.app"
ln -s Six.app "$tmp/beside/Z-link.app"
ln -s "$tmp/elsewhere" "$tmp/alias"
: > "$tmp/file/plain"
raw=$tmp/raw/$(printf 'x\377').app
bundle "$raw" id:com.example.raw
bundle "$tmp/disk/Volumes/SystemRoot/Host.app" id:com.example.host
bundle "$tmp/disk/Guest.app" id:com.example.guest
for kind in garbage pipe directory; do bundle "$tmp/$kind/Good.app" id:com.example.good; mkdir -p "$tmp/$kind/Bad.app/Contents"; done
echo garbage > "$tmp/garbage/Bad.app/Contents/Info.plist"
mkfifo "$tmp/pipe/Bad.app/Contents/Info.plist"
mkdir "$tmp/directory/Bad.app/Contents/Info.plist"

# expect STATUS OUTPUT arguments...: OUTPUT is the sorted standard output
expect() {
	want_status=$1 want=$2
	shift 2
	checks=$((checks + 1))
	HOME=${fake_home-$tmp/home} timeout 20 "$tmp/mdfind" "$@" > "$tmp/out" 2> "$tmp/err"
	status=$?
	got=$(tr '\0' '|' < "$tmp/out" | LC_ALL=C sort)
	if [ "$status" != "$want_status" ] || [ "$got" != "$want" ]; then
		note_failure "mdfind $*: status $status, output '$got'"
		cat "$tmp/err"
	elif [ "$want_status" != 0 ] && [ ! -s "$tmp/err" ]; then
		note_failure "mdfind $*: failed without a message"
	fi
}
q() { echo "kMDItemCFBundleIdentifier == \"$1\""; }
said() {
	checks=$((checks + 1))
	grep -q "$1" "$tmp/err" || note_failure "standard error does not say '$1'"
}

expect 0 "$apps/One.app" "$(q com.example.one)"
said "only the application folders"
expect 0 "$apps/Utilities/Two.app" "kMDItemCFBundleIdentifier=='com.example.two'"
expect 0 "$apps/One.app" 'kMDItemCFBundleIdentifier = "com.example.one"'
expect 0 "$apps/One.app/Contents/Helpers/Help.app" "$(q com.example.help)"
expect 0 "$tmp/root/System/Applications/Three.app" "$(q com.example.three)"
expect 0 "$tmp/home/Applications/Four.app" "$(q com.example.four)"
expect 0 "$apps/One.app|" -0 "$(q com.example.one)"
# a complete search without a result is an answer
expect 0 "" "$(q com.example.five)"
expect 0 0 -count "$(q com.example.five)"
expect 0 "" -0 "$(q com.example.five)"
expect 0 0 -onlyin "$tmp/elsewhere" -count "$(q com.example.one)"
expect 0 1 -count "$(q com.example.one)"
expect 0 "" "$(q COM.EXAMPLE.ONE)"
# HOME naming the root makes /Applications one of the folders twice
fake_home=$tmp/root
expect 0 1 -count "$(q com.example.one)"
fake_home=
expect 0 1 -count "$(q com.example.one)"
unset fake_home

expect 0 "$tmp/elsewhere/Five.app" -onlyin "$tmp/elsewhere" "$(q com.example.five)"
expect 0 "$tmp/elsewhere/Five.app" -onlyin "$tmp/alias" "$(q com.example.five)"
expect 0 "$tmp/linked/Five.app" -onlyin "$tmp/linked" "$(q com.example.five)"
expect 0 "$tmp/beside/Six.app" -onlyin "$tmp/beside" "$(q com.example.six)"
# the link made first, so that one of the two directories lists a link first
mkdir "$tmp/beside2" && ln -s Six.app "$tmp/beside2/A-link.app" && bundle "$tmp/beside2/Six.app" id:com.example.six
expect 0 "$tmp/beside2/Six.app" -onlyin "$tmp/beside2" "$(q com.example.six)"
expect 0 1 -onlyin "$tmp/beside" -count "$(q com.example.six)"
expect 0 "$raw" -onlyin "$tmp/raw" "$(q com.example.raw)"

expect 0 "$tmp/disk/Guest.app" -onlyin "$tmp/disk" "$(q com.example.guest)"
said "not searched"
expect 0 "" -onlyin "$tmp/disk" "$(q com.example.host)"
said "not searched"
expect 0 "" -onlyin "$tmp/disk/Volumes" "$(q com.example.host)"
said "not searched"
expect 1 "" -onlyin "$tmp/disk/Volumes/SystemRoot" "$(q com.example.host)"
said "not searched"
expect 1 "" -onlyin "$tmp/disk/Volumes/SystemRoot/Host.app" "$(q com.example.host)"

# an Info.plist that cannot be read: what was found is listed, the status says it may not be all
for kind in garbage pipe directory; do
	expect 1 "$tmp/$kind/Good.app" -onlyin "$tmp/$kind" "$(q com.example.good)"
	said "Bad.app/Contents/Info.plist"
	expect 1 "" -onlyin "$tmp/$kind" -count "$(q com.example.good)"
	expect 1 "" -onlyin "$tmp/$kind" "$(q com.example.one)"
	expect 1 "" -onlyin "$tmp/$kind" -count "$(q com.example.one)"
done

# a link that cannot be followed may hide a bundle; a dangling link or a loop does not
mkdir "$tmp/unfollowed" "$tmp/dangling"
bundle "$tmp/unfollowed/Good.app" id:com.example.good
ln -s "$(printf '%0300d' 0)" "$tmp/unfollowed/long"
expect 1 "$tmp/unfollowed/Good.app" -onlyin "$tmp/unfollowed" "$(q com.example.good)"
said "unfollowed/long"
bundle "$tmp/dangling/Good.app" id:com.example.good
ln -s nowhere "$tmp/dangling/gone"
ln -s self "$tmp/dangling/self"
expect 0 "$tmp/dangling/Good.app" -onlyin "$tmp/dangling" "$(q com.example.good)"

expect 1 "" -onlyin "$tmp/absent" "$(q com.example.one)"
expect 1 "" -onlyin "$tmp/file/plain" "$(q com.example.one)"

expect 2 ""
expect 2 "" -name report
expect 2 "" -onlyin "$tmp/file" -name plain
expect 2 "" -onlyin "$tmp/file"
expect 2 "" -onlyin
expect 2 "" -onlyin "$tmp/file" -onlyin "$tmp/elsewhere" "$(q com.example.one)"
expect 2 "" report
expect 2 "" "kMDItemDisplayName == \"One\""
expect 2 "" "$(q 'com.example.*')"
expect 2 "" "$(q com.example.one) || kMDItemFSName == \"x\""
expect 2 "" "kMDItemCFBundleIdentifier != \"com.example.one\""
expect 2 "" 'kMDItemCFBundleIdentifier === "com.example.one"'
expect 2 "" "$(q com.example.one)c"
expect 2 "" "$(q '')"
expect 2 "" -live "$(q com.example.one)"
expect 2 "" -literal "$(q com.example.one)"

# root reads anything, so these need an ordinary user
if [ "$(id -u)" != 0 ]; then
	bundle "$tmp/sealed/Good.app" id:com.example.good
	mkdir "$tmp/sealed/closed"
	# searchable but not readable: only listing it fails
	chmod 111 "$tmp/sealed/closed"
	expect 1 "$tmp/sealed/Good.app" -onlyin "$tmp/sealed" "$(q com.example.good)"
	chmod 700 "$tmp/sealed/closed"
	bundle "$tmp/sealed/Bad.app" id:com.example.good
	chmod 0 "$tmp/sealed/Bad.app/Contents/Info.plist"
	expect 1 "$tmp/sealed/Good.app" -onlyin "$tmp/sealed" "$(q com.example.good)"
else
	echo "SKIP: the unreadable file and directory cases, running as root"
fi

echo "$checks checks, $failures failures"
[ "$failures" = 0 ]
