#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# build_all.sh OUTDIR: builds every stub library of lib/*.spec into OUTDIR/lib (one call of stubgen.py, in an order where a library that another re-exports comes
# first), then runs check_exports.py: each library must have the exports its spec and its names list say. Needs FW_BASE: a folder with lib/libSystem.tbd and
# root/usr/lib/libobjc.A.dylib (and lib/CoreFoundation.framework for the specs that link it). Run it from a clean export of the repository to be sure that all
# needed files are committed: git archive HEAD src/startup/mldr/macos/fwstubs | tar -x -C NEWFOLDER.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:?usage: build_all.sh OUTDIR}
B=${FW_BASE:?set FW_BASE to a folder with lib/libSystem.tbd and root/usr/lib/libobjc.A.dylib}
[ -f "$B/lib/libSystem.tbd" ] && [ -f "$B/root/usr/lib/libobjc.A.dylib" ] || { echo "build_all.sh: $B has no lib/libSystem.tbd or root/usr/lib/libobjc.A.dylib" >&2; exit 1; }
ORDER="AE CarbonCore LaunchServices CoreServices HIServices PrintCore ApplicationServices IOKit IOSurface OpenGL QuartzCore CoreData CoreImage CoreSVG CollectionViewCore DiskArbitration AudioToolbox UniformTypeIdentifiers libxml2 libdbus"
SPECS=()
for n in $ORDER; do [ -f "$HERE/lib/$n.spec" ] || { echo "build_all.sh: lib/$n.spec is missing" >&2; exit 1; }; SPECS+=("$HERE/lib/$n.spec"); done
for f in "$HERE"/lib/*.spec; do case " $ORDER " in *" $(basename "$f" .spec) "*) ;; *) echo "build_all.sh: $f is not in the order list of this script" >&2; exit 1 ;; esac; done
python3 -I "$HERE/stubgen.py" --libsystem "$B/lib" --libobjc "$B/root/usr/lib/libobjc.A.dylib" --out "$OUT/out" --lib-out "$OUT/lib" "${SPECS[@]}"
python3 -I "$HERE/check_exports.py" "$OUT/lib" "${SPECS[@]}"
