#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel

# Run in a Darling guest with a Mach-O executable and an empty scratch directory.
set -euo pipefail

binary=${1:?usage: $0 <Mach-O executable> <empty scratch directory>}
work=${2:?usage: $0 <Mach-O executable> <empty scratch directory>}
codesign=${CODESIGN:-codesign}
mkdir -p "$work"
test -z "$(ls -A "$work")"

app="$work/Fixture.app"
contents="$app/Contents"
nested="$contents/Resources/nested"
executable="$contents/MacOS/fixture"
resource="$nested/resource"
outside="$work/outside"
finderinfo=5445585474747874000000000000000000000000000000000000000000000000

expect_missing() {
	if xattr -p "$1" "$2" >/dev/null 2>&1; then
		printf '%s: remains after signing: %s\n' "$2" "$1" >&2
		return 1
	fi
}

mkdir -p "$nested" "$contents/MacOS"
cp "$binary" "$executable"
cat > "$contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
 <key>CFBundleExecutable</key><string>fixture</string>
 <key>CFBundleIdentifier</key><string>org.darling.codesign.tests.strip-xattrs</string>
 <key>CFBundlePackageType</key><string>APPL</string>
</dict>
</plist>
PLIST
printf 'resource\n' > "$resource"
printf 'outside resource\n' > "$outside"
for path in "$app" "$nested" "$executable" "$resource" "$outside"; do
	xattr -wx com.apple.FinderInfo "$finderinfo" "$path"
	xattr -w org.darling.codesign.keep keep "$path"
done
for path in "$executable" "$resource" "$outside"; do
	xattr -w com.apple.ResourceFork fork "$path"
done
xattr -w com.apple.quarantine '0081;00000000;Fixture;' "$app"

"$codesign" --force --sign - --strip-disallowed-xattrs "$app"
"$codesign" --verify --strict "$app"
for path in "$app" "$executable" "$resource"; do
	expect_missing com.apple.FinderInfo "$path"
	test "$(xattr -p org.darling.codesign.keep "$path")" = keep
done
for path in "$executable" "$resource"; do
	expect_missing com.apple.ResourceFork "$path"
done
xattr -p com.apple.FinderInfo "$nested" >/dev/null
xattr -p com.apple.quarantine "$app" >/dev/null

ln -s ../../../../outside "$nested/external-link"
"$codesign" --force --sign - --strip-disallowed-xattrs "$app"
xattr -p com.apple.FinderInfo "$outside" >/dev/null
test "$(xattr -p com.apple.ResourceFork "$outside")" = fork

file="$work/file"
cp "$binary" "$file"
xattr -wx com.apple.FinderInfo "$finderinfo" "$file"
xattr -w com.apple.ResourceFork fork "$file"
xattr -w org.darling.codesign.keep keep "$file"
"$codesign" --force --sign - --strip-disallowed-xattrs "$file"
"$codesign" --verify --strict "$file"
expect_missing com.apple.FinderInfo "$file"
expect_missing com.apple.ResourceFork "$file"
test "$(xattr -p org.darling.codesign.keep "$file")" = keep

xattr -wx com.apple.FinderInfo "$finderinfo" "$file"
if "$codesign" --sign - --strip-disallowed-xattrs "$file"; then
	echo 'signed an existing signature without --force' >&2
	exit 1
fi
xattr -p com.apple.FinderInfo "$file" >/dev/null
ln -s file "$work/direct-link"
"$codesign" --force --sign - --strip-disallowed-xattrs "$work/direct-link"
test -L "$work/direct-link"
expect_missing com.apple.FinderInfo "$file"
test "$(xattr -p org.darling.codesign.keep "$file")" = keep

echo 'PASS: signing strips only disallowed xattrs and keeps external symlink targets intact'
