#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# run_guest_xpc.sh [WORKDIR]: builds libxpc (build.sh), makes a fresh private root with make_root.sh, puts the new libxpc
# into that private root (never into the shared one), compiles guest_xpc.c and guest_pasteboard.c and runs them with first_window.sh --no-window under a 60 s limit; prints hashes.
# The guest gets its own home and temp folder inside the root from first_window.sh.
# Env, all needed: FW_BASE (folder with lib/, root/usr/lib, sdk/ and launch/), LIBXPC_SRC (darling-libxpc checkout at its pin), ENGINES (launcher and dyld builds); TIMEOUT (seconds, default 60).
set -eu
: "${FW_BASE:?set FW_BASE}" "${ENGINES:?set ENGINES to the folder with the launcher and dyld builds}" "${LIBXPC_SRC:?set LIBXPC_SRC to a darling-libxpc checkout}"
HERE="$(cd "$(dirname "$0")" && pwd)"; B="$FW_BASE"; W="${1:-${TMPDIR:-/tmp}/guest_xpc_run}"
ENG="$ENGINES"; X="$LIBXPC_SRC"; SDK="$B/sdk"
S="$SDK/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk"
mkdir -p "$W"; R="$W/root"
"$HERE/build.sh" "$W/lib" > /dev/null
"$B/launch/make_root.sh" "$R" > /dev/null
for d in native system; do [ -d "$B/root/usr/lib/$d" ] && { mkdir -p "$R/usr/lib/$d"; cp -cpR "$B/root/usr/lib/$d/." "$R/usr/lib/$d/"; }; done
cp -c "$W/lib/libxpc.dylib" "$R/usr/lib/system/libxpc.dylib"
clang -arch arm64 -mmacosx-version-min=11.0 -w -nostdinc -fblocks -D__APPLE__ -D__MACH__ -DDARLING -D_DARWIN_C_SOURCE -I"$X/include" \
	-I"$SDK/basic-headers" -isystem "$(clang -print-resource-dir)/include" -isystem "$S/usr/include" -I"$SDK/framework-include" -I"$SDK/framework-private-include" \
	-c "$HERE/guest_xpc.c" -o "$W/guest_xpc.o"
clang -arch arm64 -mmacosx-version-min=11.0 -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains "$W/guest_xpc.o" "$W/lib/libxpc.dylib" "$B/lib/libSystem.tbd" \
	"$R/usr/lib/libobjc.A.dylib" "$R/usr/lib/libdispatch.dylib" -o "$W/guest_xpc"
codesign -s - -f "$W/guest_xpc" 2> /dev/null
(cd "$R" && find . -type f | while read -r f; do case "$(file -b "$f")" in Mach-O*) echo "$(shasum -a 256 "$f" | cut -c1-12) ${f#.}" ;; esac; done | sort -k2)
# the pasteboard guest: CoreFoundation's CFPasteboard over these objects, no service
clang -arch arm64 -mmacosx-version-min=11.0 -w -nostdinc -fblocks -D__APPLE__ -D__MACH__ -DDARLING -D_DARWIN_C_SOURCE -I"$SDK/src/external/corefoundation/include" \
	-I"$SDK/basic-headers" -isystem "$(clang -print-resource-dir)/include" -isystem "$S/usr/include" -I"$SDK/framework-include" -I"$SDK/framework-private-include" \
	-c "$HERE/guest_pasteboard.c" -o "$W/guest_pasteboard.o"
clang -arch arm64 -mmacosx-version-min=11.0 -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains "$W/guest_pasteboard.o" -F"$B/lib" -framework CoreFoundation "$W/lib/libxpc.dylib" \
	"$B/lib/libSystem.tbd" "$R/usr/lib/libobjc.A.dylib" -o "$W/guest_pasteboard"
codesign -s - -f "$W/guest_pasteboard" 2> /dev/null
set +e; rc=0
# the protected start of first_window.sh (sandbox, vchroot, home and temp folder of its own inside the root, memory watch, --limit seconds, status 142 at the limit):
# the guest reads only its root, so the programs are copied into it. guest_pasteboard has no connection to the Mac's pasteboard service.
for g in guest_xpc guest_pasteboard; do
	echo "== $g"
	cp -c "$W/$g" "$R/$g"
	"$B/launch/first_window.sh" --no-window --engines "$ENG" --root "$R" --limit "${TIMEOUT:-60}" "$R/$g"
	r=$?; echo "rc=$r"; [ $r = 0 ] || rc=$r
done
exit $rc
