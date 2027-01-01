#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# linkroot.sh LIBDIR OUTDIR: a tree of symbolic links that puts every library of LIBDIR (a .framework or a .dylib) at its install name under OUTDIR, for
#   - the host linker: clang ... -Wl,-syslibroot,OUTDIR (so that a re-export by install path is found), and
#   - dmac: OUTDIR/dylib-args.txt has one "GUEST_PATH=HOST_PATH" per line, for a launcher that takes --dylib.
# Nothing is copied or deleted; a link that is there is replaced by the same link.
set -eu
[ $# = 2 ] && [ -d "$1" ] || { echo "usage: linkroot.sh LIBDIR OUTDIR" >&2; exit 2; }
LIB=$(cd "$1" && pwd) OUT=$2 # absolute, so that the links do not dangle
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd); : > "$OUT/dylib-args.txt"
for f in "$LIB"/*.framework/Versions/*/* "$LIB"/*.dylib; do
	case $f in */Versions/Current/*) continue ;; esac # the same file as in its own version folder
	[ -f "$f" ] && [ ! -L "$f" ] || continue
	file "$f" | grep -q 'Mach-O.*dynamically linked shared library' || continue
	inst=$(otool -D "$f" | tail -n 1)
	case "$inst" in /*) ;; *) continue ;; esac
	mkdir -p "$OUT$(dirname "$inst")"; ln -sfn "$f" "$OUT$inst"
	echo "$inst=$f" >> "$OUT/dylib-args.txt"
done
echo "$(wc -l < "$OUT/dylib-args.txt") libraries linked under $OUT"
