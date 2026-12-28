#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# cc.sh obj FILE OUT [clang flags]: compiles one cocotron Objective-C file for one architecture (the first of host_prefix/targets.tsv,
# arm64; x86_64 is not compiled) against Darling's own headers, with no Apple SDK header, so that host_prefix_test.sh can read the
# undefined symbols. Env: DARLING (a Darling checkout whose header submodules are present: src/external/{objc4,icu,cctools,Libinfo,
# dyld,libxml2,cfnetwork,security,...}), COCOTRON (the cocotron checkout to compile).
set -e
: "${DARLING:?DARLING is not set}" "${COCOTRON:?COCOTRON is not set}"
[ "$1" = obj ] || { echo "usage: cc.sh obj FILE OUT [clang flags]" >&2; exit 2; }
f="$2"; out="$3"; shift 3
D="$DARLING"; C="$COCOTRON"
T="$(cd "$(dirname "$0")/../../../../src/startup/mldr/macos/host_prefix" && pwd)/targets.tsv"
arch="$(grep -v '^#' "$T" | head -1 | cut -f1)"; minos="$(grep -v '^#' "$T" | head -1 | cut -f2)"
SDK="$D/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk"
exec clang -arch "$arch" -mmacosx-version-min="$minos" -c -o "$out" -w -ferror-limit=0 -nostdinc -fPIC -x objective-c \
	-DDARLING -D__APPLE__ -D__DYNAMIC__ -D__MACH__ -D_DARWIN_C_SOURCE -D_POSIX_C_SOURCE -DDARWIN -DTARGET_OS_MAC=1 -DPLATFORM_MacOSX \
	-fblocks -DOBJC_OLD_DISPATCH_PROTOTYPES=1 \
	-I "$C/CoreGraphics/include" -I "$C/AppKit/include" -I "$C/AppKit/private-include" -I "$C/AppKit" -I "$C/Onyx2D/include" \
	-I "$C/QuartzCore/include" -I "$C/CoreGraphics/WaylandSupport" -I "$C/CoreGraphics" -I "$C" -I "$C/CoreText" -I "$C/CoreText/include" \
	-I "$D/src/frameworks/OpenGL/include" -I "$D/framework-include" -I "$D/framework-private-include" -I "$D/src/include" \
	-I "$D/src/external/IOKitUser/darling/include" -isystem "$(clang -print-resource-dir)/include" \
	-idirafter "$D/basic-headers" -idirafter "$SDK/usr/include" \
	-include math.h -include stdlib.h -include CoreFoundation/CoreFoundation.h -include Foundation/Foundation.h \
	"$f" "$@"
