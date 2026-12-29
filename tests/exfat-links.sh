#!/bin/bash
# Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
#
# Guest test for links on FAT/exFAT volumes.  Neither filesystem can store a
# symbolic link; Darling keeps them as Minshall+French "XSym" files that
# macOS programs see as real symbolic links (lstat, readlink, path lookup).
# link() there makes such a symbolic link to the existing file (a Darling
# extension; macOS fails link() on these filesystems).
#
# Usage: exfat-links.sh <dir-on-exfat> [path-to-unxip_extract]
#   The directory must be on an exFAT or FAT volume, e.g. a loop-mounted
#   image (mkfs.exfat img; udisksctl loop-setup -f img) seen in the guest
#   under /Volumes/SystemRoot/run/media/<user>/<label>.
# Prints PASS/FAIL lines and exits non-zero if anything failed.

DIR=${1:?usage: exfat-links.sh <dir-on-exfat> [path-to-unxip_extract]}
EXTRACT=${2:-/usr/libexec/unxip_extract}
fails=0
pass() { echo "PASS $1"; }
fail() { echo "FAIL $1"; fails=$((fails + 1)); }
eq() { if [ "$2" = "$3" ]; then pass "$1"; else fail "$1 (got '$2', want '$3')"; fi; }
t() { local d=$1; shift; if "$@" >/dev/null 2>&1; then pass "$d"; else fail "$d"; fi; }
nt() { local d=$1; shift; if "$@" >/dev/null 2>&1; then fail "$d"; else pass "$d"; fi; }

W=$DIR/exfatlinks.$$
T=$(mktemp -d /tmp/exfatlinks.XXXXXX) || exit 2
trap 'cd /; rm -rf "$W" "$T"' EXIT
mkdir "$W" && cd "$W" || exit 2

# Symbolic links
printf 'data\n' > file
t "symlink to a file is created" ln -s file flink
t "it is a symbolic link" test -L flink
eq "readlink" "$(readlink flink)" file
eq "reading through it" "$(cat flink 2>&1)" data
eq "ls -l shows a link" "$(ls -l flink | cut -c1)" l
eq "lstat size is the target length" "$(stat -f %z flink)" 4
nt "creating it again fails" ln -s other flink

mkdir -p Foo.framework/Versions/A/Resources
printf 'binary\n' > Foo.framework/Versions/A/Foo
printf 'plist\n' > Foo.framework/Versions/A/Resources/Info.plist
t "directory symlink" ln -s A Foo.framework/Versions/Current
t "chained symlink" ln -s Versions/Current/Foo Foo.framework/Foo
t "symlink through a symlink" ln -s Versions/Current/Resources Foo.framework/Resources
eq "file through a chain" "$(cat Foo.framework/Foo 2>&1)" binary
eq "file under a directory link" "$(cat Foo.framework/Resources/Info.plist 2>&1)" plist
eq "listing through a directory link" "$(ls Foo.framework/Versions/Current/ | tr '\n' ' ')" "Foo Resources "
t "cd through a directory link" sh -c 'cd "$1"' _ Foo.framework/Versions/Current/Resources
eq "find -type l sees the links" "$(find Foo.framework -type l | sort | tr '\n' ' ')" \
	"Foo.framework/Foo Foo.framework/Resources Foo.framework/Versions/Current "

t "dangling symlink is created" ln -s missing dangling
t "dangling symlink is a link" test -L dangling
nt "dangling symlink does not resolve" test -e dangling
t "removing a link" rm flink
nt "the link is gone" test -L flink
eq "its target is untouched" "$(cat file)" data

# Hard links become symbolic links to the existing file
t "hard link is created" ln file hard
eq "hard link reads the file" "$(cat hard 2>&1)" data
printf 'more\n' >> hard
eq "writes through it reach the file" "$(cat file | tr '\n' ' ')" "data more "
mkdir sub
t "hard link in another directory" ln file sub/hard2
eq "it reaches the file" "$(head -1 sub/hard2 2>&1)" data
nt "hard link to a directory fails" ln sub subhard

# unxip's extractor onto the volume: links stay links
mkdir -p "$T/src/d/s" && cd "$T/src" || exit 2
printf 'header\n' > d/a.h
ln d/a.h d/s/b.h
ln -s a.h d/sym.h
find . | cpio -o -H odc > "$T/t.cpio" 2>/dev/null || exit 2
mkdir "$W/x" && cd "$W/x" || exit 2
if "$EXTRACT" < "$T/t.cpio" 2> "$T/err"; then pass "extract: exit status 0"; else fail "extract: exit status 0"; cat "$T/err"; fi
t "extract: symlink is a link" test -L d/sym.h
eq "extract: symlink" "$(cat d/sym.h 2>&1)" header
eq "extract: hard link" "$(cat d/s/b.h 2>&1)" header

[ "$fails" -eq 0 ]
