#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# HIToolbox (event part) for the first window, arm64, Darling's SDK headers only.
# usage: [LIBSYSTEM_TBD=file] build.sh HEADERTREE OUTDIR   HEADERTREE: a Darling-only header tree (basic-headers, framework-include, framework-private-include, Developer/.../MacOSX.sdk); OUTDIR: gets HIToolbox.framework
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"; REPO="$(cd "$HERE/../../../../.." && pwd)"
D=${1:?header tree}; OUT=${2:?out dir}; F="$REPO/src/frameworks"; H="$F/Carbon/HIToolbox"; W="$OUT/work"; LS="$REPO/src/startup/mldr/macos/libsystem"
SDK="$D/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk"; RES=$(clang -print-resource-dir)/include
SRCS="CarbonEventsCore CarbonEventQueue CarbonEventLoop CarbonEventStream CarbonEvents CarbonEventTargets"
mkdir -p "$W"
# the checkout's own headers of the frameworks below HIToolbox first (QD.h, AE/AEPrivate.h), then the shared Darling-only tree in its order
FLAGS=(-arch arm64 -mmacosx-version-min=11.0 -w -ferror-limit=0 -nostdinc -fPIC -fblocks
  -DDARLING -D__APPLE__ -D__DYNAMIC__ -D__MACH__ -D_DARWIN_C_SOURCE -DDARWIN -DTARGET_OS_MAC=1 -DPLATFORM_MacOSX -D__DARLING__
  -I "$H/src" -I "$H/include" -I "$H/include/HIToolbox" -I "$F/ApplicationServices/QD/include" -I "$F/CoreServices/include"
  -I "$F/ApplicationServices/HIServices/include" -I "$F/ApplicationServices/ATS/include" -I "$REPO/framework-private-include" -I "$REPO/framework-include"
  -I "$D/basic-headers" -isystem "$RES" -isystem "$SDK/usr/include" -I "$D/framework-include" -I "$D/framework-private-include")
objs=()
for s in $SRCS; do clang "${FLAGS[@]}" -x c -c "$H/src/$s.c" -o "$W/$s.o"; objs+=("$W/$s.o"); done
clang "${FLAGS[@]}" -x c -c "$HERE/stubs.c" -o "$W/stubs.o"; objs+=("$W/stubs.o")
# link inputs: the private libSystem and tbd files for the dylibs that do not exist yet
T="$W/tbd"; mkdir -p "$T"
. "$HERE/tbd-symbols.sh"
python3 -I "$HERE/mk_tbd.py" /System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation "$T/CoreFoundation.tbd" $CF_SYMS
python3 -I "$HERE/mk_tbd.py" /System/Library/Frameworks/CoreGraphics.framework/Versions/A/CoreGraphics "$T/CoreGraphics.tbd" $CG_SYMS
python3 -I "$HERE/mk_tbd.py" /System/Library/Frameworks/CoreServices.framework/Versions/A/CoreServices "$T/CoreServices.tbd" $CS_SYMS
python3 -I "$HERE/mk_tbd.py" /System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/HIServices.framework/Versions/A/HIServices "$T/HIServices.tbd" $HS_SYMS
FW="$OUT/root/System/Library/Frameworks/Carbon.framework/Versions/A/Frameworks/HIToolbox.framework"; mkdir -p "$FW/Versions/A"
INST=/System/Library/Frameworks/Carbon.framework/Versions/A/Frameworks/HIToolbox.framework/Versions/A/HIToolbox
clang -arch arm64 -mmacosx-version-min=11.0 -dynamiclib -nostdlib -install_name "$INST" -current_version 1 -compatibility_version 1 \
  -Wl,-undefined,error "${objs[@]}" "${LIBSYSTEM_TBD:-$LS/libSystem.tbd}" "$T/CoreFoundation.tbd" "$T/CoreGraphics.tbd" "$T/CoreServices.tbd" "$T/HIServices.tbd" \
  -o "$FW/Versions/A/HIToolbox" 2> "$W/link.log" || { cat "$W/link.log"; exit 1; }
ln -sfn A "$FW/Versions/Current"; ln -sfn Versions/Current/HIToolbox "$FW/HIToolbox"
echo "built $FW/Versions/A/HIToolbox"
