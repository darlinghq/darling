#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# build_imageio.sh OUTDIR: ImageIO for real, arm64, from this repository's src/frameworks/ImageIO, over Onyx2D's image sources.
# Static: libtexturecodec (the ASTC decoder, as in Darling's CMakeLists). HEIF: the host ELF call table _elfcalls is not there in a macOS guest, so it stays NULL
# (real/elfcalls_none.c) and ImageIOHEIF.m answers "not supported" by its own check. GIF, JPEG and JPEG inside TIFF are read through the real libgif, libjpeg and libtiff below Onyx2D. libpng and libtiff sit below Onyx2D, ImageIO calls none itself.
# Output: OUTDIR/ImageIO (a dylib with Darling's install name and 1.0.0/1.0.0), OUTDIR/BUILD.txt. Headers: Darling's SDK only, -DOS_OBJECT_USE_OBJC=0, no linker init switch.
set -eu
OUT=$1; B=${FW_BASE:?set FW_BASE to the folder that holds sdk/ (Darling sources and SDK headers), lib/ and root/usr/lib}; H=$B/sdk; L=$B/lib; R=$B/root/usr/lib
S=$H/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk; RC=$(clang -print-resource-dir)/include;
HERE=$(cd "$(dirname "$0")" && pwd); mkdir -p "$OUT/obj"
# The sources are this repository's (src/frameworks/ImageIO/src and src/libtexturecodec), not the copy in the sdk folder, which may be of another revision of Darling.
REPO_SRC=$(cd "$HERE/../../../.." && pwd)
for d in frameworks/ImageIO/src libtexturecodec/src libtexturecodec/include; do
	[ -d "$REPO_SRC/$d" ] || { echo "build_imageio.sh: no $REPO_SRC/$d (run it from a checkout of the repository)" >&2; exit 1; }
done
SRC=$REPO_SRC/frameworks/ImageIO/src; TC=$REPO_SRC/libtexturecodec/src
rm -f "$OUT/ImageIO" # an older library must not survive a failed link
INC="-nostdinc -I$SRC -I$H/basic-headers -isystem $RC -isystem $S/usr/include -I$H/framework-include -I$H/framework-private-include -I$H/src/include -I$REPO_SRC/libtexturecodec/include -I$REPO_SRC/startup/mldr/elfcalls -I$REPO_SRC/startup/mldr/host-heif"
OBJC="-arch arm64 -mmacosx-version-min=11.0 -fPIC -Os -fno-stack-protector -fblocks -fconstant-cfstrings -fexceptions -fobjc-exceptions -fno-objc-arc -w -DOBJC_OLD_DISPATCH_PROTOTYPES=1 -DDEPLOYMENT_TARGET_MACOSX=1 -D__CONSTANT_CFSTRINGS__=1 -D__CONSTANT_STRINGS__=1 -DDARLING -DOS_OBJECT_USE_OBJC=0 -D__DYNAMIC__ -D_DARWIN_C_SOURCE -DDARWIN -DTARGET_OS_MAC=1 -DPLATFORM_MacOSX -D__APPLE__ -D__MACH__ -D_FORTIFY_SOURCE=0 -include math.h -include stdlib.h -include CoreFoundation/CoreFoundation.h -include Foundation/Foundation.h"
objs=()
for f in CGImageSource.m CGImageDestination.m CGImageProperties.m CGImageMetadataXMP.m ImageIOASTC.m ImageIOHEIF.m CGImageMetadata.c; do
	clang $OBJC $INC -x objective-c -c "$SRC/$f" -o "$OUT/obj/$f.o"; objs+=("$OUT/obj/$f.o")
done
for f in "$TC"/*.c; do
	clang -arch arm64 -mmacosx-version-min=11.0 -fPIC -Os -fno-stack-protector -fvisibility=hidden -w -nostdinc -I"$TC" -I$REPO_SRC/libtexturecodec/include -I$H/basic-headers -isystem "$RC" -isystem "$S/usr/include" -c "$f" -o "$OUT/obj/tc_$(basename "$f").o"; objs+=("$OUT/obj/tc_$(basename "$f").o")
done
clang -arch arm64 -mmacosx-version-min=11.0 -fPIC -Os -c "$HERE/real/elfcalls_none.c" -o "$OUT/obj/elfcalls_none.o"; objs+=("$OUT/obj/elfcalls_none.o")
LINK=(clang -arch arm64 -dynamiclib -mmacosx-version-min=11.0 -nostdlib -install_name /System/Library/Frameworks/ImageIO.framework/Versions/A/ImageIO -current_version 1.0.0 -compatibility_version 1.0.0
	-Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache -L"$L" -lSystem "${objs[@]}" "$R/libobjc.A.dylib" "$R/libc++abi.dylib" "$L/Foundation.framework/Versions/C/Foundation"
	"$L/CoreFoundation.framework/Versions/A/CoreFoundation" "$L/Onyx2D.framework/Versions/A/Onyx2D" -o "$OUT/ImageIO")
"${LINK[@]}" > "$OUT/link.log" 2>&1 || { cat "$OUT/link.log" >&2; echo "build_imageio.sh: the link failed" >&2; exit 1; }
grep -v 'deprecated' "$OUT/link.log" || true
codesign -s - -f "$OUT/ImageIO" || { echo "build_imageio.sh: codesign failed" >&2; exit 1; }
{ echo "ImageIO, arm64, real (Darling src/frameworks/ImageIO); fwstubs tree: $(git -C "$HERE" status --porcelain . 2>/dev/null | wc -l | tr -d " ") changed files"
  echo "head $(git -C "$HERE" rev-parse HEAD 2>/dev/null || echo unknown) (fwstubs); sources: src/frameworks/ImageIO/src and src/libtexturecodec/src of this repository (ASTC, static)"
  echo "command ${LINK[*]}"; echo "sha256 $(shasum -a 256 "$OUT/ImageIO" | cut -d' ' -f1)"
  echo "HEIF: not supported here (no _elfcalls host table, real/elfcalls_none.c); ASTC: real; XMP: real (CGImageMetadataXMP.m); PNG and TIFF decode in Onyx2D over libpng and libtiff"
} > "$OUT/BUILD.txt"
