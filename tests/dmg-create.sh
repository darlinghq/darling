#!/bin/bash
# Creates, attaches, changes, detaches and converts disk images with hdiutil in a running Darling, see dmg-create.md.
# Usage: tests/dmg-create.sh, with the launcher under test first in PATH.
set -u
if [ "${1:-}" != --guest ]; then
	work=$(mktemp -d "${TMPDIR:-/tmp}/dmg-create.XXXXXX")
	cp "$0" "$work/test.sh"
	timeout -s KILL 600 darling shell /bin/bash "/Volumes/SystemRoot$work/test.sh" --guest "/Volumes/SystemRoot$work" \
		</dev/null >"$work/log" 2>&1
	result=$?
	cat "$work/log"
	rm -rf "$work"
	exit $result
fi

W=$2
failures=0
cd "$W" || exit 1

t() {
	local what=$1
	shift
	if "$@" >out.txt 2>err.txt; then
		echo "PASS: $what"
	else
		echo "FAIL: $what"
		cat out.txt err.txt
		failures=$((failures + 1))
	fi
}

# attaches an image and sets M to its mount point
attach() {
	hdiutil attach -plist "$1" >at.plist || return 1
	M=$(sed -n 's|.*<string>\(/Volumes/.*\)</string>.*|\1|p' at.plist | head -1)
	[ -n "$M" ]
}

# whether a volume has the test files
same() {
	diff -r src "$1" && [ "$(xattr -p test.attr "$1/a")" = value ] && [ "$(stat -f %Lp "$1/a")" = 640 ]
}

change_files() {
	cp -Rp src/. "$1/" && same "$1" && echo more >>"$1/sub/f" && rm "$1/sub/f" && cp src/sub/f "$1/sub/f" &&
		mv "$1/big" "$1/big2" && mv "$1/big2" "$1/big"
}

write_cycle() {
	attach "$1" || return 1
	change_files "$M"
	local result=$?
	hdiutil detach "$M" && [ $result = 0 ] && attach "$1" || return 1
	same "$M"
	result=$?
	hdiutil detach "$M" -force && return $result
}

read_only() {
	attach "$1" || return 1
	same "$M"
	local result=$?
	touch "$M/new" 2>/dev/null && result=1
	hdiutil detach "$M" && return $result
}

mkdir -p src/sub
echo hello >src/a
echo x >src/sub/f
ln src/a src/b
ln -s a src/l
dd if=/dev/urandom of=src/big bs=65536 count=40 2>/dev/null
chmod 640 src/a
xattr -w test.attr value src/a

# the output is a property list with the image's path, and nothing else
create_sparse() {
	hdiutil create -size 16g -fs HFS+ -volname App -type SPARSE -plist "$W/sparse" >created 2>&1 &&
		[ "$(plutil -convert xml1 -o - created | grep -c '<string>')" = 1 ] &&
		grep -q "<string>$W/sparse.sparseimage</string>" created && [ -f sparse.sparseimage ]
}
t "create a 16 GB sparse image" create_sparse
t "write to a sparse image" write_cycle sparse.sparseimage

t "create a plain image" hdiutil create -size 20m -fs HFS+ -volname Plain plain
t "a plain image is the bare disk" [ "$(stat -f %z plain.dmg)" = 20971520 ]
t "write to a plain image" write_cycle plain.dmg

t "create a sparse bundle" hdiutil create -size 64m -fs "Case-sensitive HFS+" -volname Bundle -type SPARSEBUNDLE bundle
t "write to a sparse bundle" write_cycle bundle.sparsebundle

t "convert to UDZO" hdiutil convert sparse.sparseimage -format UDZO -o small
t "read a UDZO image" read_only small.dmg
t "convert to a sparse image" hdiutil convert small.dmg -format UDSP -o back
t "write to a converted image" write_cycle back.sparseimage

folder_name() {
	attach folder.dmg && hdiutil detach "$M" && [ "$M" = /Volumes/src ]
}
t "create an image of a folder" hdiutil create -srcfolder src folder.dmg
t "its volume has the folder's name" folder_name
t "its volume has the folder's files" read_only folder.dmg

exists() {
	hdiutil create -size 20m plain 2>refused
	[ $? = 1 ] && [ "$(head -1 refused)" = "hdiutil: create failed - File exists" ]
}
t "an existing image is not replaced" exists

twice() {
	local first second result
	first=$(hdiutil attach plain.dmg) && second=$(hdiutil attach plain.dmg) && [ "$first" = "$second" ]
	result=$?
	hdiutil detach /Volumes/Plain && return $result
}
t "attach a writable image twice" twice

modes() {
	hdiutil attach -readonly plain.dmg || return 1
	touch /Volumes/Plain/new 2>/dev/null
	local written=$?
	hdiutil detach /Volumes/Plain && [ $written != 0 ] && hdiutil attach -readwrite plain.dmg || return 1
	touch /Volumes/Plain/new
	written=$?
	hdiutil detach /Volumes/Plain && return $written
}
t "attach with -readonly and -readwrite" modes

create_attached() {
	hdiutil create -size 8m -volname Attached -attach attached.dmg && touch /Volumes/Attached/new
	local result=$?
	hdiutil detach /Volumes/Attached && return $result
}
t "create and attach" create_attached

flags() {
	attach plain.dmg && touch "$M/flags" && chflags uappnd "$M/flags" && hdiutil detach "$M" && attach plain.dmg &&
		[ "$(stat -f %Sf "$M/flags")" = uappnd ]
	local result=$?
	chflags 0 "$M/flags"
	rm -f "$M/flags"
	hdiutil detach "$M" && return $result
}
t "BSD flags are kept" flags

# with -force the volume goes away at once, its image is complete when the file is closed
busy() {
	attach plain.dmg || return 1
	exec 9>"$M/open"
	echo data >&9
	hdiutil detach "$M" && return 1
	local start=$SECONDS i
	hdiutil detach "$M" -force || return 1
	[ $((SECONDS - start)) -lt 20 ] || return 1
	exec 9>&-
	for i in 1 2 3 4 5 6 7 8 9 10; do
		attach plain.dmg && break
		sleep 1
	done
	[ "$(cat "$M/open")" = data ] && touch "$M/writable"
	local result=$?
	hdiutil detach "$M" && return $result
}
t "detach a busy volume" busy

moved() {
	attach plain.dmg && mv plain.dmg moved.dmg && hdiutil detach "$M" && attach moved.dmg && touch "$M/after"
	local result=$?
	hdiutil detach "$M" && return $result
}
t "detach after the image was moved" moved

# another process, which could be a mount in another prefix, reads the image: no writable volume, but a volume
shared() {
	perl -e 'open(F, "<", $ARGV[0]) and flock(F, 1) or die; print "locked\n"; close(STDOUT); sleep 60' moved.dmg >locked &
	local reader=$! i result
	for i in 1 2 3 4 5 6 7 8 9 10; do
		[ -s locked ] && break
		sleep 1
	done
	attach moved.dmg && ! touch "$M/shared" 2>/dev/null && [ -f "$M/after" ]
	result=$?
	hdiutil detach "$M" || result=1
	kill $reader
	wait $reader 2>/dev/null
	return $result
}
t "attach an image which another process reads" shared

# "10.0" in lastMountedVersion is what Mac OS X leaves there (TN1150)
foreign() {
	hdiutil create -size 8m -fs HFS+ -layout NONE -volname Other other || return 1
	local at sum
	for at in 1032 $((8388608 - 1024 + 8)); do
		printf 10.0 | dd of=other.dmg bs=1 seek=$at conv=notrunc 2>/dev/null
	done
	sum=$(shasum other.dmg)
	attach other.dmg || return 1
	touch "$M/new" 2>/dev/null
	local result=$?
	hdiutil detach "$M" && [ $result != 0 ] && [ "$sum" = "$(shasum other.dmg)" ]
}
t "a volume that another system wrote last is read-only" foreign

echo "$failures failures"
[ $failures = 0 ]
