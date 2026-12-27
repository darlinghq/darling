#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
#
# Test of codesign's bundle signing and verification, to run in a Darling guest (it needs the guest's CoreFoundation, so
# it is not part of the host ctest tests). Builds a bundle with nested code from two of darlingserver's fixtures (an
# unsigned arm64 program and a universal one signed by Apple's codesign), signs it, and checks that each kind of
# tampering makes `codesign -v` fail and that unsupported or unsafe requests are refused.
#
# usage: guest-bundle-test.sh <darlingserver tests/fixtures/codesign directory> <scratch directory>

set -u
FIXTURES=${1:?usage: $0 <fixtures directory> <scratch directory>}
WORK=${2:?usage: $0 <fixtures directory> <scratch directory>}
failures=0

pass() { echo "ok: $1"; }
fail() { echo "FAIL: $1"; failures=$((failures + 1)); }

# expect_ok NAME CMD...: the command succeeds
expect_ok() {
	name=$1; shift
	if "$@" > "$WORK/out.txt" 2>&1; then pass "$name"; else fail "$name: $(head -3 "$WORK/out.txt")"; fi
}

# expect_fail NAME PATTERN CMD...: the command fails and says PATTERN
expect_fail() {
	name=$1; pattern=$2; shift 2
	if "$@" > "$WORK/out.txt" 2>&1; then fail "$name: succeeded"; elif grep -q -- "$pattern" "$WORK/out.txt"; then pass "$name"; else fail "$name: said $(head -3 "$WORK/out.txt")"; fi
}

# the scratch directory is new or empty: nothing is deleted here
if [ -n "$(ls -A "$WORK" 2> /dev/null)" ]; then echo "$WORK is not empty" >&2; exit 2; fi
mkdir -p "$WORK"
N=$WORK/Outer.app
O=$N/Contents
I=$O/PlugIns/Inner.bundle/Contents

plist() { # plist DIR EXECUTABLE IDENTIFIER
	printf '<?xml version="1.0"?>\n<plist version="1.0"><dict><key>CFBundleExecutable</key><string>%s</string><key>CFBundleIdentifier</key><string>%s</string></dict></plist>\n' "$2" "$3" > "$1/Info.plist"
}

mkdir -p "$O/MacOS" "$O/Resources" "$I/MacOS" "$I/Resources"
cp "$FIXTURES/unsigned" "$O/MacOS/outer"
cp "$FIXTURES/unsigned" "$I/MacOS/inner"
cp "$FIXTURES/fat-adhoc" "$O/MacOS/helper-fat"
echo hello > "$I/Resources/r.txt"
echo data > "$O/Resources/o.txt"
ln -s ../Resources/o.txt "$O/MacOS/link"
plist "$O" outer org.test.outer
plist "$I" inner org.test.inner

# nested code has to be signed first
expect_fail "outer bundle with unsigned nested code is not signed" "not signed at all" codesign -f -s - "$N"
[ ! -e "$O/_CodeSignature" ] && pass "a failed signing writes nothing" || fail "a failed signing left _CodeSignature"
expect_ok "inner bundle signs" codesign -f -s - "$O/PlugIns/Inner.bundle"
expect_ok "outer bundle signs" codesign -f -s - "$N"
expect_ok "outer bundle verifies" codesign -v "$N"
expect_ok "outer bundle verifies with a verbosity level" codesign --verify --verbose=4 "$N"
grep -q 'valid on disk' "$WORK/out.txt" && pass "verbosity level prints verification status" || fail "missing verification status"
expect_ok "verbosity can be reset" codesign --verify --verbose --verbose=0 "$N"
[ ! -s "$WORK/out.txt" ] && pass "zero verbosity is silent" || fail "zero verbosity printed verification status"
expect_fail "signing again needs --force" "already signed" codesign -s - "$N"

# tampering with what is sealed
cp "$O/MacOS/helper-fat" "$WORK/helper.bak"
printf '\001' | dd of="$O/MacOS/helper-fat" bs=1 seek=33000 conv=notrunc 2> /dev/null
expect_fail "second slice of nested universal code modified" "code page was modified" codesign -v "$N"
cp "$WORK/helper.bak" "$O/MacOS/helper-fat"
printf '\001' | dd of="$O/MacOS/helper-fat" bs=1 seek=17000 conv=notrunc 2> /dev/null
expect_fail "first slice of nested universal code modified" "code page was modified" codesign -v "$N"
cp "$WORK/helper.bak" "$O/MacOS/helper-fat"
expect_ok "restored" codesign -v "$N"

echo changed > "$I/Resources/r.txt"
expect_fail "resource of the nested bundle modified" "file modified: Resources/r.txt" codesign -v "$N"
echo hello > "$I/Resources/r.txt"

cp "$I/MacOS/inner" "$WORK/inner.bak"
printf '\001' | dd of="$I/MacOS/inner" bs=1 seek=100 conv=notrunc 2> /dev/null
expect_fail "executable of the nested bundle modified" "code page was modified" codesign -v "$N"
cp "$WORK/inner.bak" "$I/MacOS/inner"

cp "$I/Info.plist" "$WORK/inner-info.bak"
echo '<!-- -->' >> "$I/Info.plist"
expect_fail "Info.plist of the nested bundle modified" "Info.plist was modified" codesign -v "$N"
cp "$WORK/inner-info.bak" "$I/Info.plist"

echo changed > "$O/Resources/o.txt"
expect_fail "resource of the outer bundle modified" "file modified" codesign -v "$N"
echo data > "$O/Resources/o.txt"

touch "$O/Resources/added.txt"
expect_fail "file added" "file added" codesign -v "$N"
rm "$O/Resources/added.txt"

mv "$O/Resources/o.txt" "$WORK/o.bak"
expect_fail "file removed" "file modified\|file missing" codesign -v "$N"
mv "$WORK/o.bak" "$O/Resources/o.txt"

touch "$N/outside.txt"
expect_fail "file next to Contents" "unsealed contents" codesign -v "$N"
rm "$N/outside.txt"

ln -sf ../Resources/other.txt "$O/MacOS/link"
expect_fail "link target changed" "file modified" codesign -v "$N"
ln -sf ../Resources/o.txt "$O/MacOS/link"
expect_ok "all restored" codesign -v "$N"

# a directory the rules omit is not sealed, so what is in it is not looked at
mkdir "$O/Resources/.DS_Store"
echo x > "$O/Resources/.DS_Store/y"
expect_ok "content of an omitted directory" codesign -v "$N"
rm -r "$O/Resources/.DS_Store"

# a notarization ticket, which is stapled to the bundle after signing, is not part of the seal (QUIRK in bundle.c)
echo ticket > "$O/CodeResources"
expect_ok "ticket added" codesign -v "$N"
echo ticket > "$I/CodeResources"
expect_ok "ticket added to the nested bundle" codesign -v "$N"
rm "$I/CodeResources"
T=$WORK/Ticket.app
cp -R "$N" "$T"
expect_ok "bundle with a ticket signs" codesign -f -s - "$T"
grep -q '<key>CodeResources</key>' "$T/Contents/_CodeSignature/CodeResources" && fail "the ticket was sealed" || pass "the ticket is not sealed"
rm "$T/Contents/CodeResources"
expect_ok "ticket removed" codesign -v "$T"
rm "$O/CodeResources"
for added in CodeResources2 Resources/CodeResources MacOS/CodeResources; do
	echo ticket > "$O/$added"
	expect_fail "$added is not a ticket" "file added" codesign -v "$N"
	rm "$O/$added"
done
expect_ok "without a ticket again" codesign -v "$N"

# Contents that is a link out of the bundle
mkdir "$WORK/Link.app"
ln -s "$O" "$WORK/Link.app/Contents"
expect_fail "Contents is a link" "not a directory" codesign -v "$WORK/Link.app"

# a bare executable whose signature seals a bundle's resources is not enough on its own
expect_fail "executable of a bundle alone" "no resources" codesign -v "$O/MacOS/outer"

# a nested bundle replaced by its executable alone
mv "$O/PlugIns/Inner.bundle" "$WORK/Inner.bundle.bak"
cp "$WORK/Inner.bundle.bak/Contents/MacOS/inner" "$O/PlugIns/Inner.bundle"
expect_fail "nested bundle replaced by its executable" "no resources" codesign -v "$N"
rm "$O/PlugIns/Inner.bundle"
mv "$WORK/Inner.bundle.bak" "$O/PlugIns/Inner.bundle"
expect_ok "nested bundle back" codesign -v "$N"

# nested code sealed as Apple's codesign does it: a requirement, and the CDHash of one slice
B=$WORK/Universal.app
H=$B/Contents/MacOS/helper
HELPER='identifier "org.test.helper"'
mkdir -p "$B/Contents/MacOS"
cp "$FIXTURES/unsigned" "$B/Contents/MacOS/host"
plist "$B/Contents" host org.test.universal
for name in helper other; do
	cp "$FIXTURES/fat-adhoc" "$WORK/$name"
	codesign -f -s - -i "org.test.$name" "$WORK/$name" 2> /dev/null
	for arch in x86_64 arm64; do lipo -thin $arch "$WORK/$name" -output "$WORK/$name.$arch"; done
done
cdhash() { codesign -d -vvv "$1" 2>&1 | sed -n 's/^CDHash=//p'; }
X=$(cdhash "$WORK/helper.x86_64")
Y=$(cdhash "$WORK/helper.arm64")

# sealed CODE CDHASH [REQUIREMENT]: the application with CODE as its helper, and with such an entry for it
sealed() {
	cp "$1" "$H"
	codesign -f -s - "$B" 2> /dev/null
	resources=$B/Contents/_CodeSignature/CodeResources
	old=$(shasum -a 256 < "$resources" | cut -c1-64)
	HASH=$(echo "$2" | xxd -r -p | base64) REQUIREMENT=${3-none} perl -0777 -pi -e '
		my $entry = "<key>cdhash</key><data>$ENV{HASH}</data>";
		$entry .= "<key>requirement</key><string>$ENV{REQUIREMENT}</string>" if $ENV{REQUIREMENT} ne "none";
		s{(<key>MacOS/helper</key>\s*<dict>).*?(</dict>)}{$1$entry$2}s' "$resources"
	# the ad-hoc signature of the application holds the hash of CodeResources
	OLD=$old NEW=$(shasum -a 256 < "$resources" | cut -c1-64) perl -0777 -pi -e '
		my ($old, $new) = map { pack "H*", $_ } @ENV{"OLD", "NEW"};
		s/\Q$old\E/$new/g' "$B/Contents/MacOS/host"
}
# accepted NAME CODE CDHASH [REQUIREMENT] and refused NAME CODE CDHASH [REQUIREMENT]
accepted() { name=$1; shift; sealed "$@"; expect_ok "$name" codesign --verify --deep --strict "$B"; }
refused() { name=$1; shift; sealed "$@"; expect_fail "$name" "file modified: MacOS/helper" codesign --verify --deep --strict "$B"; }

U=$WORK/helper
accepted "universal nested code, CDHash of the first slice" "$U" "$X" "$HELPER"
accepted "universal nested code, CDHash of the second slice" "$U" "$Y" "$HELPER"
accepted "requirement that names both slices" "$U" "$X" "cdhash H\"$X\" or cdhash H\"$Y\""
refused "requirement that names the first slice only" "$U" "$X" "cdhash H\"$X\""
refused "requirement that names the second slice only" "$U" "$Y" "cdhash H\"$Y\""
refused "requirement for other code" "$U" "$X" 'identifier "org.test.other"'
refused "requirement for a certificate" "$U" "$X" "$HELPER and anchor apple generic"
refused "requirement that does not parse" "$U" "$X" "nonsense here"
refused "requirement that is empty" "$U" "$X" ""
refused "no requirement" "$U" "$X"
refused "CDHash of no slice" "$U" 0000000000000000000000000000000000000000 "$HELPER"
T=$WORK/helper.x86_64
accepted "nested code with one slice" "$T" "$X" "$HELPER"
refused "one slice, requirement for other code" "$T" "$X" 'identifier "org.test.other"'
refused "one slice, requirement that does not parse" "$T" "$X" "nonsense here"
refused "one slice, no requirement" "$T" "$X"

# the helper changes after the application is signed
sealed "$U" "$X" "$HELPER"
lipo -create "$WORK/helper.x86_64" "$WORK/other.arm64" -output "$H"
expect_fail "second slice replaced by other signed code" "file modified: MacOS/helper" codesign -v "$B"
lipo -create "$WORK/other.x86_64" "$WORK/helper.arm64" -output "$H"
expect_fail "first slice replaced by other signed code" "file modified: MacOS/helper" codesign -v "$B"
lipo -create "$WORK/helper.x86_64" "$WORK/helper.arm64" -output "$H"
expect_ok "the slices of the sealed code put together again" codesign -v "$B"

# a failed signing leaves the bundle as it was: here the executable is a script, which cannot be signed
M=$WORK/Script.app
mkdir -p "$M/Contents/MacOS"
printf '#!/bin/sh\necho hi\n' > "$M/Contents/MacOS/script"
chmod +x "$M/Contents/MacOS/script"
plist "$M/Contents" script org.test.script
expect_fail "executable that is not Mach-O" "cannot sign" codesign -f -s - "$M"
[ ! -e "$M/Contents/_CodeSignature" ] && pass "no CodeResources after the failure" || fail "CodeResources written although signing failed"

# an executable name that leaves the bundle
E=$WORK/Escape.app
mkdir -p "$E/Contents/MacOS"
cp "$FIXTURES/unsigned" "$WORK/outside-exe"
plist "$E/Contents" ../../../outside-exe org.test.escape
expect_fail "CFBundleExecutable with a path" "not a file name" codesign -f -s - "$E"
expect_ok "the file outside is untouched" cmp "$FIXTURES/unsigned" "$WORK/outside-exe"

# a framework with versions, on its own and in an application
F=$WORK/Kit.framework
framework() { # framework DIR: a signed framework with the version A
	mkdir -p "$1/Versions/A/Resources"
	cp "$FIXTURES/unsigned" "$1/Versions/A/Kit"
	echo hello > "$1/Versions/A/Resources/r.txt"
	plist "$1/Versions/A/Resources" Kit org.test.kit
	ln -s A "$1/Versions/Current"
	ln -s Versions/Current/Kit "$1/Kit"
	ln -s Versions/Current/Resources "$1/Resources"
	codesign -f -s - "$1"
}
expect_ok "framework signs" framework "$F"
[ -f "$F/Versions/A/_CodeSignature/CodeResources" ] && pass "the seal is in the version" || fail "no CodeResources in the version"
expect_ok "framework verifies" codesign --verify --deep --strict "$F"
expect_ok "version of a framework verifies" codesign -v "$F/Versions/A"
expect_ok "framework is displayed" codesign -d -v "$F"
grep -q '^Identifier=org.test.kit$' "$WORK/out.txt" && pass "identifier of the framework" || fail "wrong identifier of the framework"
A=$WORK/Host.app
K=$A/Contents/Frameworks/Kit.framework
mkdir -p "$A/Contents/MacOS" "$A/Contents/Frameworks" "$A/Contents/Resources"
cp "$FIXTURES/unsigned" "$A/Contents/MacOS/host"
plist "$A/Contents" host org.test.host
cp -R "$F" "$K"
expect_ok "application with a framework signs" codesign -f -s - "$A"
expect_ok "application with a framework verifies" codesign --verify --deep --strict "$A"

echo changed > "$K/Versions/A/Resources/r.txt"
expect_fail "resource of the framework modified" "file modified: Resources/r.txt" codesign -v "$A"
echo hello > "$K/Versions/A/Resources/r.txt"
printf '\001' | dd of="$K/Versions/A/Kit" bs=1 seek=100 conv=notrunc 2> /dev/null
expect_fail "executable of the framework modified" "code page was modified" codesign -v "$A"
cp "$F/Versions/A/Kit" "$K/Versions/A/Kit"
echo '<!-- -->' >> "$K/Versions/A/Resources/Info.plist"
expect_fail "Info.plist of the framework modified" "Info.plist was modified" codesign -v "$A"
cp "$F/Versions/A/Resources/Info.plist" "$K/Versions/A/Resources/Info.plist"
mv "$K/Versions/A/Kit" "$WORK/Kit.moved"
ln -s ../../../../../../Kit.moved "$K/Versions/A/Kit"
expect_fail "executable of the framework is a link" "not a regular file" codesign -v "$A"
rm "$K/Versions/A/Kit"
mv "$WORK/Kit.moved" "$K/Versions/A/Kit"

# what may be next to the current version
for extra in extra .hidden Versions/extra; do
	touch "$K/$extra"
	expect_fail "file $extra in the framework" "unsealed contents" codesign -v "$A"
	rm "$K/$extra"
done
for extra in Extra .DS_Store; do
	mkdir "$K/$extra"
	expect_fail "directory $extra in the framework" "unsealed contents" codesign -v "$A"
	rmdir "$K/$extra"
done
for target in /usr/bin/true Versions/Current/Kit Versions/Current/../../../Headers Versions/Current//Headers Versions/B/Headers ././Versions/Current/Headers; do
	ln -s "$target" "$K/Headers"
	expect_fail "link Headers -> $target in the framework" "unsealed contents" codesign -v "$A"
	rm "$K/Headers"
done
ln -s A "$K/Versions/B"
expect_fail "version that is a link" "unsealed contents" codesign -v "$A"
rm "$K/Versions/B"
ln -s Versions/Current/Headers "$K/Headers"
ln -s ./Versions/A/Modules "$K/Modules"
touch "$K/.DS_Store" "$K/Versions/.DS_Store"
expect_ok "link to a missing directory, and .DS_Store" codesign -v "$A"
rm "$K/Headers" "$K/Modules" "$K/.DS_Store" "$K/Versions/.DS_Store"

# the link Current
for target in A/ ../Versions/A ././A; do
	ln -sfn "$target" "$K/Versions/Current"
	expect_fail "Current -> $target" "unsealed contents" codesign -v "$A"
done
cp -R "$K/Versions/A" "$WORK/moved"
ln -sfn ../../../../../moved "$K/Versions/Current"
expect_fail "Current leads out of the framework" "unsealed contents" codesign -v "$A"
rm "$K/Versions/Current"
expect_fail "no current version" "bundle format unrecognized" codesign -v "$A"
ln -s ./A "$K/Versions/Current"
expect_ok "Current -> ./A" codesign -v "$A"
ln -sfn A "$K/Versions/Current"

# other versions: only the code that is sealed
cp -R "$K/Versions/A" "$K/Versions/B"
expect_ok "second version that is the same code" codesign -v "$A"
echo changed > "$K/Versions/B/Resources/r.txt"
expect_fail "second version modified" "modified or invalid version" codesign -v "$A"
codesign -f -s - "$K/Versions/B" 2> /dev/null
expect_ok "second version with a signature of its own" codesign -v "$K/Versions/B"
expect_fail "second version that is other code" "modified or invalid version" codesign -v "$A"
rm -r "$K/Versions/B"
mkdir "$K/Versions/B"
expect_fail "second version that is empty" "modified or invalid version" codesign -v "$A"
rmdir "$K/Versions/B"
expect_ok "framework restored" codesign --verify --deep --strict "$A"

# where sealed links may lead: signing takes any, verifying does not
R=$K/Versions/A/Resources
sealed_link() { # sealed_link TARGET: the application, sealed again with this link in its framework
	ln -sfn "$1" "$R/link"
	codesign -f -s - "$K" 2> /dev/null && codesign -f -s - "$A" 2> /dev/null
}
echo data > "$A/Contents/Resources/o.txt"
echo data > "$WORK/outside.txt"
for target in ../../../../../../../outside.txt /usr/bin/true ../../../../../../../../../../../../../../../usr/bin/true missing ../_CodeSignature/CodeResources ../../../../../Info.plist ../../../../../..; do
	sealed_link "$target" || fail "signing with the link $target"
	expect_fail "link out of the framework: $target" "invalid destination" codesign -v "$A"
done
for target in r.txt Info.plist .. ../Kit ../../../Kit ../../../../../Resources/o.txt /System/Library/CoreServices/SystemVersion.plist; do
	sealed_link "$target" || fail "signing with the link $target"
	expect_ok "link that may be there: $target" codesign -v "$A"
done

# a framework without versions keeps its Info.plist in Resources too
U=$WORK/Flat.framework
mkdir -p "$U/Resources"
cp "$FIXTURES/unsigned" "$U/Kit"
plist "$U/Resources" Kit org.test.flat
expect_ok "framework without versions signs" codesign -f -s - "$U"
expect_ok "framework without versions verifies" codesign -v "$U"

# in a place for nested code, a directory with a dot in its name is a bundle and any other is not
P=$WORK/Plain.app
mkdir -p "$P/Contents/MacOS" "$P/Contents/plain"
cp "$FIXTURES/unsigned" "$P/Contents/MacOS/host"
plist "$P/Contents" host org.test.plain
cp "$FIXTURES/unsigned" "$P/Contents/plain/data"
plist "$P/Contents/plain" data org.test.data
expect_ok "directory without a dot" codesign -f -s - "$P"
grep -q '<key>plain/Info.plist</key>' "$P/Contents/_CodeSignature/CodeResources" && pass "its files are sealed" || fail "the files of the directory are not sealed"
mv "$P/Contents/plain" "$P/Contents/plain.bundle"
expect_fail "directory with a dot" "not signed at all" codesign -f -s - "$P"

# requests that are refused
expect_fail "no matching identity" "no matching signing identity" codesign -s org.darling.codesign.tests.MissingIdentity "$N"
expect_fail "keychain with ad-hoc identity" "requires a certificate identity" codesign --keychain "$WORK/unused.keychain" -s - "$N"
expect_fail "--deep when signing" "not supported" codesign -f --deep -s - "$N"
expect_fail "signing option when verifying" "only goes with signing" codesign -v -f "$N"

# Signing with a code flag runs /usr/bin/codesign_allocate, which looks for the tool in the developer directory. In a
# prefix without developer tools that search fails, so point it at the copy that comes with Darling. (CODESIGN_ALLOCATE
# does not help: a helper named there has to carry Apple's signature.)
if ! xcrun --find codesign_allocate > /dev/null 2>&1; then
	export DEVELOPER_DIR=/Library/Developer/DarlingCLT
fi
# a bundle of its own: the outer one has been tampered with, and has universal nested code
H=$WORK/Flags.app
mkdir -p "$H/Contents/MacOS"
cp "$FIXTURES/unsigned" "$H/Contents/MacOS/host"
plist "$H/Contents" host org.test.flags
expect_ok "signs with the hardened runtime flag" codesign -f -o runtime -s - "$H"
codesign -d -v "$H" 2> "$WORK/out.txt"
grep -q "flags=0x10002(" "$WORK/out.txt" && pass "the flag is displayed" || fail "the flag is not displayed: $(grep flags= "$WORK/out.txt")"
expect_ok "the bundle signed with the flag verifies" codesign -v "$H"

echo "$failures failures"
[ "$failures" -eq 0 ]
