#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# run_guest_events.sh [WORKDIR]: repeats the HIToolbox event test in a real arm64 guest after any new build.
#   builds a fresh private root with make_root.sh (copies of lib/ and root/usr/lib, plus the native and system
#   folders of root/usr/lib), compiles guest_events.c, runs it with first_window.sh --no-window under a 60 s limit, prints the hash of every library.
#   Nothing of ours is put into the root and nothing is written into FW_BASE.
#   Env: FW_BASE (folder with lib/, root/usr/lib, sdk/ and launch/), ENGINES (folder of the launcher and dyld builds), both needed; TIMEOUT (seconds, default 60).
set -eu
: "${FW_BASE:?set FW_BASE to the folder with lib/, root/usr/lib, sdk/ and launch/}" "${ENGINES:?set ENGINES to the folder with the launcher and dyld builds}"
HERE="$(cd "$(dirname "$0")" && pwd)"; B="$FW_BASE"; W="${1:-${TMPDIR:-/tmp}/guest_events_run}"
ENG="$ENGINES"; SDK="$B/sdk"
mkdir -p "$W"; R="$W/root"
"$B/launch/make_root.sh" "$R" > /dev/null
for d in native system; do [ -d "$B/root/usr/lib/$d" ] && { mkdir -p "$R/usr/lib/$d"; cp -cpR "$B/root/usr/lib/$d/." "$R/usr/lib/$d/"; }; done
S="$SDK/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk"
clang -arch arm64 -mmacosx-version-min=11.0 -w -nostdinc -fblocks -D__APPLE__ -D__MACH__ -DDARLING -D_DARWIN_C_SOURCE \
	-I "$SDK/basic-headers" -isystem "$(clang -print-resource-dir)/include" -isystem "$S/usr/include" \
	-I "$SDK/framework-include" -I "$SDK/framework-private-include" -c "$HERE/guest_events.c" -o "$W/guest_events.o"
clang -arch arm64 -mmacosx-version-min=11.0 -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$B/lib" -lSystem "$W/guest_events.o" \
	-F"$B/lib" -framework CoreFoundation -framework CoreGraphics -framework HIToolbox "$R/usr/lib/libobjc.A.dylib" -o "$W/guest_events"
codesign -s - -f "$W/guest_events" 2> /dev/null
(cd "$R" && find . -type f | while read -r f; do case "$(file -b "$f")" in Mach-O*) echo "$(shasum -a 256 "$f" | cut -c1-12) ${f#.}" ;; esac; done | sort -k2)
set +e
# the protected start of first_window.sh (sandbox, vchroot, home and temp folder of its own inside the root, memory watch, --limit seconds, status 142 at the limit):
# the guest reads only its root, so the program is copied into it
cp -c "$W/guest_events" "$R/guest_events"
"$B/launch/first_window.sh" --no-window --engines "$ENG" --root "$R" --limit "${TIMEOUT:-60}" "$R/guest_events"
rc=$?; echo "rc=$rc"; exit $rc
