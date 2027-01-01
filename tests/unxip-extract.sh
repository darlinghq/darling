#!/bin/sh
# Made by Lê Đình Quốc Hưng @bobbyshop-vui
#
# Guest test for unxip's payload extractor (/usr/libexec/unxip_extract), which
# reads a cpio stream on stdin and extracts it into the current directory.
#
#   - hard links stay hard links and symbolic links stay symbolic links
#   - a hard link member takes the content of the file it links to: Xcode
#     payloads store a same-length placeholder on the second and later
#     members of a group, which must not overwrite the content
#   - in newc archives the data of a group may come on its last member only
#   - modes come from the archive, not from the umask, without set-ID bits
#
# Usage: unxip-extract.sh [path-to-unxip_extract]
# Prints PASS/FAIL lines and exits non-zero if anything failed.

EXTRACT=${1:-/usr/libexec/unxip_extract}
fails=0
pass() { echo "PASS $1"; }
fail() { echo "FAIL $1"; fails=$((fails + 1)); }
eq() { if [ "$2" = "$3" ]; then pass "$1"; else fail "$1 (got '$2', want '$3')"; fi; }
inode() { ls -id "$1" | awk '{print $1}'; }

T=$(mktemp -d /tmp/unxiptest.XXXXXX) || exit 2
trap 'cd /; rm -rf "$T"' EXIT
umask 022

mkdir -p "$T/src/d/sub" "$T/src/Foo.framework/Versions/A/Resources"
cd "$T/src" || exit 2
printf 'header\n' > d/a.h
ln d/a.h d/sub/b.h
ln -s a.h d/sym.h
printf 'binary\n' > Foo.framework/Versions/A/Foo
printf 'plist\n' > Foo.framework/Versions/A/Resources/Info.plist
ln -s A Foo.framework/Versions/Current
ln -s Versions/Current/Foo Foo.framework/Foo
ln -s Versions/Current/Resources Foo.framework/Resources
find . | cpio -o -H odc > "$T/main.cpio" 2>/dev/null || { echo "FAIL cannot create the test archive"; exit 2; }

mkdir -p "$T/newc/h" && cd "$T/newc" && printf 'shared\n' > h/one && ln h/one h/two && ln h/one h/three
find . | cpio -o -H newc > "$T/newc.cpio" 2>/dev/null || exit 2

# odc entry: NAME MODE INO NLINK DATA (dev 1, uid/gid 0, mtime 0)
odc() {
	printf '070707%06o%06o%06o%06o%06o%06o%06o%011o%06o%011o%s\0%s' \
		1 "$3" "$2" 0 0 "$4" 0 0 $((${#1} + 1)) ${#5} "$1" "$5"
}
{
	odc p/real $((0100444)) 5 2 'content!'
	odc q/link $((0100444)) 5 2 'XXXXXXXX'
	odc TRAILER!!! 0 0 1 ''
} > "$T/placeholder.cpio"
{
	odc group $((0100775)) 6 1 'x'
	odc setid $((0106755)) 7 1 'x'
	odc TRAILER!!! 0 0 1 ''
} > "$T/modes.cpio"

# extract ARCHIVE DIR: run the extractor in DIR, keep stderr in $T/err
extract() { mkdir -p "$2" && (cd "$2" && "$EXTRACT" < "$1" 2> "$T/err"); }
status() { if extract "$1" "$2"; then pass "$3: exit status 0"; else fail "$3: exit status 0"; cat "$T/err"; fi; }

O=$T/out
status "$T/main.cpio" "$O" "odc tree"
eq "d/a.h" "$(cat "$O/d/a.h" 2>&1)" header
eq "hard link d/sub/b.h" "$(cat "$O/d/sub/b.h" 2>&1)" header
eq "hard link shares the inode" "$(inode "$O/d/sub/b.h")" "$(inode "$O/d/a.h")"
[ -L "$O/d/sym.h" ] && pass "d/sym.h is a symlink" || fail "d/sym.h is a symlink"
eq "d/sym.h target" "$(readlink "$O/d/sym.h")" a.h
[ -L "$O/Foo.framework/Versions/Current" ] && pass "Versions/Current is a symlink" || fail "Versions/Current is a symlink"
eq "Foo.framework/Foo" "$(cat "$O/Foo.framework/Foo" 2>&1)" binary
eq "Foo.framework/Resources/Info.plist" "$(cat "$O/Foo.framework/Resources/Info.plist" 2>&1)" plist

status "$T/newc.cpio" "$T/newc-out" "newc group"
for f in one two three; do
	eq "newc: h/$f" "$(cat "$T/newc-out/h/$f" 2>&1)" shared
done

status "$T/placeholder.cpio" "$T/ph" "placeholder data"
eq "placeholder data: p/real" "$(cat "$T/ph/p/real" 2>&1)" 'content!'
eq "placeholder data: q/link" "$(cat "$T/ph/q/link" 2>&1)" 'content!'

# modes are those of the archive whatever the umask, without set-ID bits
umask 077
status "$T/modes.cpio" "$T/modes" "modes"
eq "modes: group" "$(ls -l "$T/modes/group" | cut -c1-10)" -rwxrwxr-x
eq "modes: set-ID bits are dropped" "$(ls -l "$T/modes/setid" | cut -c1-10)" -rwxr-xr-x

[ "$fails" -eq 0 ]
