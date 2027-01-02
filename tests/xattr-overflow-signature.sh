#!/bin/sh
# Copyright (C) 2027 Lubos Dolezel
#
# The signature of a bundle whose files have extended attributes that a host file system does not hold itself: what
# Darling keeps them in is not a file of the bundle. "._" files of anyone else are, whatever they look like.
#
# Usage: xattr_overflow_signature.sh

dir=$(mktemp -d /tmp/xattr-signature.XXXXXX) || exit 2
cd "$dir" || exit 2
fail=0

mkdir -p T.bundle/Contents/Resources T.bundle/Contents/MacOS
cp /usr/bin/true T.bundle/Contents/MacOS/T
cat > T.bundle/Contents/Info.plist <<P
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict><key>CFBundleIdentifier</key><string>org.darlinghq.tests.xattr</string>
<key>CFBundleExecutable</key><string>T</string>
<key>CFBundlePackageType</key><string>BNDL</string></dict></plist>
P
echo sealed > T.bundle/Contents/Resources/sealed.txt
codesign -f -s - T.bundle || exit 2

expect() {
	codesign --verify --strict T.bundle > out 2>&1
	got=$?
	# 1: what is sealed does not match (errSecCSBadResource, -67054)
	if [ "$got" != "$2" ] || { [ "$2" = 1 ] && ! grep -q "sealed resource" out; }; then
		echo "FAIL $1: status $got, not $2"; cat out; fail=1
	fi
}

expect "signed" 0

# too large for a block of the host's file system
big=$(printf '%08000d' 0)
for f in T.bundle/Contents/Resources/sealed.txt T.bundle/Contents/Info.plist T.bundle/Contents/Resources; do
	xattr -w com.example.big "$big" "$f" || fail=1
	[ "$(xattr -p com.example.big "$f")" = "$big" ] || { echo "FAIL attribute of $f"; fail=1; }
done
expect "large attributes" 0
[ -z "$(find T.bundle -name '.*')" ] || { echo "FAIL listed:"; find T.bundle -name '.*'; fail=1; }

side=T.bundle/Contents/Resources/._sealed.txt
echo "not AppleDouble" > "$side"
expect "a ._ file of someone else" 1
rm "$side"

# AppleDouble: magic, version, the filler, no entries
printf '\0\005\026\007\0\002\0\0Mac OS X        \0\0' > "$side"
expect "an AppleDouble file of someone else" 1
rm "$side"

printf '\0\005\026\007\0\002\0\0Darling overflow\0\0' > "$side"
expect "Darling's filler in a ._ file" 1
rm "$side"

printf '\0\005\026\007\0\002\0\0Darling overflow\0\0' > T.bundle/Contents/Resources/.~da.added
expect "Darling's filler and name without the mark" 1
rm T.bundle/Contents/Resources/.~da.added

expect "restored" 0

cd /
rm -rf "$dir"
[ $fail = 0 ] && echo "PASS: signatures beside overflowed attributes"
exit $fail
