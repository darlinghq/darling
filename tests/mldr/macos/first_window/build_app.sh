#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds FirstWindow.app and the root it runs in, from frameworks that are already linked.
#   CC_SH=FILE build_app.sh [--link-only-tbd DIR] BASE
# In:  BASE/lib, BASE/root/usr/lib (only read)
# Out: BASE/FirstWindow.app and the root of this run, RUN_ROOT (default BASE/work/rung6/root), made fresh by make_root.sh, which prints the hashes
# --link-only-tbd DIR links against stand-in .tbd files instead, to try the link and the start before the frameworks exist.
# CC_SH is a compile script with Darling's headers only, called as: CC_SH obj SOURCE OBJECT OPTIONS...
set -eu
HERE="$(cd "$(dirname "$0")" && pwd -P)"; TBD=""
if [ "${1:-}" = --link-only-tbd ]; then TBD="$2"; shift 2; fi
BASE="${1:?the folder with lib and root}"; LIB="$BASE/lib"; ROOT="$BASE/root"; RUN_ROOT="${RUN_ROOT:-$BASE/work/rung6/root}"; APP="$BASE/FirstWindow.app"
: "${CC_SH:?the compile script}"
T="$(mktemp -d "$BASE/build-app.XXXXXX")"; trap 'rm -rf -x -- "${T:?}"' EXIT
# no selector stubs: the linker would have to make them, and the app then needs only the classic runtime calls
sh "$CC_SH" obj "$HERE/FirstWindow/FirstWindow.m" "$T/FirstWindow.o" -fno-objc-msgsend-selector-stubs -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector
if [ -n "$TBD" ]; then L=("$TBD"/*.tbd)
else
	for f in AppKit Foundation; do [ -d "$LIB/$f.framework" ] || { echo "build_app: $LIB/$f.framework is not there yet" >&2; exit 3; }; done
	mkdir -p "$(dirname "$RUN_ROOT")"; FW_BASE="$BASE" "$HERE/make_root.sh" "$RUN_ROOT"
	L=(-F"$LIB" -framework AppKit -framework Foundation "$ROOT/usr/lib/libobjc.A.dylib")
fi
mkdir -p "$APP/Contents/MacOS"; cp "$HERE/FirstWindow/Info.plist" "$APP/Contents/Info.plist"
clang -arch arm64 -mmacosx-version-min=11.0 -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$LIB" -lSystem "$T/FirstWindow.o" "${L[@]}" -o "$APP/Contents/MacOS/FirstWindow" # arch-lint: guest
codesign -s - -f "$APP/Contents/MacOS/FirstWindow" 2> /dev/null
echo "ok: $APP"; otool -L "$APP/Contents/MacOS/FirstWindow" | tail -n +2
