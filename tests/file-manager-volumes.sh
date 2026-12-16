#!/bin/sh
# The File Manager's volumes with disk images attached through darling-dmg: an HFS+ image and a classic HFS image are volumes
# of their own (number, name, attributes, indexed listing, root directory lookups, ejecting), see src/file_manager_volumes.c.
# Needs DARLING_SKILLS (a darling-skills checkout) and a running Darling with the launcher under test first in PATH.
# Usage: DARLING_SKILLS=<darling-skills checkout> tests/file-manager-volumes.sh
set -u

here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
gw="/Volumes/SystemRoot$work"
failures=0

pass() { echo "PASS: $1"; }
fail() { echo "FAIL: $1"; failures=$((failures + 1)); }

guest() { # <name> <command line>: stdout and stderr go to $work/<name>.out
	timeout -s KILL 300 darling shell /bin/sh -c "{ $2; } >'$gw/$1.out' 2>&1; echo \$? >'$gw/$1.rc'" </dev/null >/dev/null 2>&1
}

cp "$here/fixtures/unmount-test.dmg" "$work/"
# the classic HFS volume of darling-dmg's fixtures (800 KiB, named ClassicFixture)
gzip -dc "$here/../src/external/darling-dmg/test/fixtures/classic-hfs.img.gz" >"$work/classic-hfs.img"

for arch in x86_64 i386; do
	if ! "$DARLING_SKILLS/darling-guest-testing/scripts/guest-cc.sh" -a $arch -o "$work/volumes-$arch" "$here/src/file_manager_volumes.c" \
		-framework CoreServices >"$work/build-$arch.out" 2>&1; then
		fail "file_manager_volumes.c does not build for $arch: $(cat "$work/build-$arch.out")"
		continue
	fi
	# (each run ejects the last volume it is given, so the images are attached for each run)
	guest "run-$arch" "hdiutil attach -quiet '$gw/unmount-test.dmg' && hdiutil attach -quiet '$gw/classic-hfs.img' \
		&& '$gw/volumes-$arch' 'Unmount Test' ClassicFixture; rc=\$?; \
		hdiutil detach -quiet '/Volumes/Unmount Test' 2>/dev/null; hdiutil detach -quiet /Volumes/ClassicFixture 2>/dev/null; exit \$rc"
	if grep -q '^PASS' "$work/run-$arch.out" 2>/dev/null; then
		pass "file manager volumes ($arch)"
	else
		fail "file manager volumes ($arch): $(tr '\n' '|' <"$work/run-$arch.out")"
	fi
done

rm -rf "$work"
[ "$failures" -eq 0 ]
