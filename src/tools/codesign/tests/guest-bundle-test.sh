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

# requests that are refused
expect_fail "no matching identity" "no matching signing identity" codesign -s org.darling.codesign.tests.MissingIdentity "$N"
expect_fail "keychain with ad-hoc identity" "requires a certificate identity" codesign --keychain "$WORK/unused.keychain" -s - "$N"
expect_fail "hardened runtime" "not supported" codesign -f -o runtime -s - "$N"
expect_fail "--deep when signing" "not supported" codesign -f --deep -s - "$N"
expect_fail "signing option when verifying" "only goes with signing" codesign -v -f "$N"

echo "$failures failures"
[ "$failures" -eq 0 ]
