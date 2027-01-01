#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# make_root.sh OUT: builds the root of ONE run in the folder OUT, fresh from the two places that hold the libraries, and prints their hashes:
#   BASE/lib          frameworks and the libraries that do not belong to usr/lib (BASE: $FW_BASE, which must be given)
#   BASE/root/usr/share the font and the licence texts, when there are any
#   BASE/root/usr/lib the base libraries (libSystem, libobjc, libdispatch, libicucore, libc++, libz, libdarlinghost)
# Everything is a copy (cp -c) at its install path, because dmac refuses links that leave the root. OUT must be new or made by this script.
set -eu
[ $# = 1 ] || { sed -n '3,7s/^# *//p' "$0" >&2; exit 2; }
B="${FW_BASE:?the folder with lib and root}"; L="$B/lib"; R="$1"; n=0
[ ! -L "${R%/}" ] || { echo "make_root: $R is a link" >&2; exit 2; }
if [ -e "$R" ]; then [ -f "$R/.made-by-make_root" ] || { echo "make_root: $R exists and is not mine" >&2; exit 2; }; rm -rf -x -- "${R:?}"; fi
mkdir -p "$R/usr/lib"; R="$(cd "$R" && pwd -P)"; : > "$R/.made-by-make_root"; [ "$R" != "$(cd "$B/root" && pwd -P)" ] || exit 2
put1() { # FILE DEST: replaced only when it differs, and by a rename, so a running guest keeps its file
	if [ -L "$1" ]; then [ "$(readlink "$2" 2> /dev/null)" = "$(readlink "$1")" ] || { rm -f "$2"; cp -P "$1" "$2"; n=$((n + 1)); }; return; fi
	cmp -s "$1" "$2" && return
	cp -cp "$1" "$2.new.$$"; mv -f "$2.new.$$" "$2"; n=$((n + 1))
}
put() { # SOURCE DEST: file by file, because some frameworks lie inside another one of the list (AE in CoreServices)
	local f
	if [ -f "$1" ]; then mkdir -p "$(dirname "$2")"; put1 "$1" "$2"; return; fi
	while IFS= read -r f; do mkdir -p "$(dirname "$2/$f")"; put1 "$1/$f" "$2/$f"; done < <(cd "$1" && find . \( -type f -o -type l \) | sed 's|^\./||')
}
rmdir "$R/usr/lib"; cp -cpR "$B/root/usr/lib" "$R/usr/lib"
if [ -d "$B/root/usr/share" ]; then cp -cpR "$B/root/usr/share" "$R/usr/share"; fi # the font and the licence texts
# the time zone of this Mac, and the three accounts that programs look for; the user of the Mac is not among them
z="$(readlink /etc/localtime 2> /dev/null)"; mkdir -p "$R/etc"
case "$z" in */zoneinfo/*) z="${z#*/zoneinfo/}"; mkdir -p "$(dirname "$R/usr/share/zoneinfo/$z")"; cp /etc/localtime "$R/usr/share/zoneinfo/$z"; ln -s "../usr/share/zoneinfo/$z" "$R/etc/localtime" ;; esac
printf '%s\n' 'nobody:*:-2:-2:nobody:/var/empty:/usr/bin/false' 'root:*:0:0:root:/var/root:/bin/sh' 'daemon:*:1:1:daemon:/var/root:/usr/bin/false' > "$R/etc/passwd"
for f in "$L"/*.dylib; do [ -f "$f" ] || continue; i="$(otool -D "$f" | tail -1)"; [ -f "$B/root$i" ] || put "$f" "$R$i"; done
for d in "$L"/*.framework; do
	b="$(basename "$d" .framework)"; [ -f "$d/$b" ] || { echo "no binary in $d" >&2; continue; }
	i="$(otool -D "$d/$b" | tail -1)"; case "$i" in */"$b.framework"/*) put "$d" "$R${i%%/$b.framework/*}/$b.framework" ;; *) echo "odd install name $i" >&2 ;; esac
done
(cd "$R" && find . -type f | while read -r f; do case "$(file -b "$f")" in Mach-O*) echo "$(shasum -a 256 "$f" | cut -c1-12) ${f#.}" ;; esac; done | sort -k2) | tee "$R.hashes"
echo "root $R: $(wc -l < "$R.hashes" | tr -d ' ') libraries"
