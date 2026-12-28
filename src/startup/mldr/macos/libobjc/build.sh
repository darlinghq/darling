#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds the private arm64 libobjc.A.dylib from pinned darlinghq/darling-objc4 (fetched, never vendored; patches/ holds the few changes)
# against our private libSystem, libdispatch (Block runtime) and libc++. No Apple SDK header is read; the headers that are not ours are APSL-2.0
# or LLVM-licensed files from the checkouts dyld-port/fetch.sh pins, wrapped read only and each listed in PROVENANCE.md.
# Env: OBJC4 (fetched checkout; fetched here if absent), CXX_EXT (dyld-port/fetch.sh tree), LS_OUT (dir with libSystem.B.dylib and
#      tbd/libSystem.tbd), LD_OUT (dir with libdispatch.dylib), CXX_OUT (dir with libc++.1.dylib and libc++abi.dylib), OUT.
# Output: $OUT/libobjc.A.dylib and $OUT/libobjc-trampolines.dylib. Mutation hooks for tests: PATCHES (patch files to apply, default all of patches/), SELFSTART (the self-start
#      source, default selfstart.c), OBJC4_UNPINNED=1 (build a changed copy of the checkout).
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
MLDR="$(cd "$HERE/.." && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
CXX_EXT="$(cd "${CXX_EXT:-$REPO/build-macos/dyld/ext}" && pwd -P)"
LS_OUT="$(cd "${LS_OUT:?LS_OUT must name the dir with libSystem.B.dylib and tbd/libSystem.tbd}" && pwd -P)"
LD_OUT="$(cd "${LD_OUT:?LD_OUT must name the dir with libdispatch.dylib}" && pwd -P)"
CXX_OUT="$(cd "${CXX_OUT:?CXX_OUT must name the dir with libc++.1.dylib and libc++abi.dylib}" && pwd -P)"
OUT="${OUT:-$REPO/build-macos/libobjc}"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd -P)"
OBJC4="${OBJC4:-$OUT/objc4-src}"
LS="$MLDR/libsystem"
RES="$(cd "$(clang -print-resource-dir)/include" && pwd -P)"
SDK="${SDK-$(xcrun --sdk macosx --show-sdk-path 2>/dev/null || true)}"
SDK="${SDK%/}"

. "$MLDR/host/host_arch.sh"
require_host_arch arm64 "the guest libobjc is built and run by the arm64-native path"
[ -d "$CXX_EXT/libcxx/include" ] && [ -d "$CXX_EXT/libcxxabi/include" ] && [ -d "$CXX_EXT/xnu/EXTERNAL_HEADERS" ] || { echo "FAIL: missing fetched sources in $CXX_EXT" >&2; exit 2; }
[ -f "$LS_OUT/libSystem.B.dylib" ] && [ -f "$LS_OUT/tbd/libSystem.tbd" ] || { echo "FAIL: missing private libSystem in $LS_OUT" >&2; exit 2; }
[ -f "$LD_OUT/libdispatch.dylib" ] || { echo "FAIL: missing libdispatch.dylib in $LD_OUT" >&2; exit 2; }
[ -f "$CXX_OUT/libc++.1.dylib" ] && [ -f "$CXX_OUT/libc++abi.dylib" ] || { echo "FAIL: missing libc++ in $CXX_OUT" >&2; exit 2; }
# OBJC4_UNPINNED=1 skips the pin check: only the mutation probes use it, on a copy they changed on purpose
[ "${OBJC4_UNPINNED:-0}" = 1 ] || "$HERE/fetch.sh" "$OBJC4" > /dev/null

W="$OUT/libobjc-build"
[ "$(basename "$W")" = libobjc-build ] || exit 1
rm -rf "$W"
mkdir -p "$W/obj" "$W/inc"

# The runtime directory is copied so the patches never touch the fetched checkout.
mkdir -p "$W/src"
cp -R "$OBJC4/runtime" "$W/src/runtime"
cp "$OBJC4/unexported_symbols" "$OBJC4/interposable.txt" "$W/src/"
PATCHES="${PATCHES-$(ls "$HERE"/patches/*.patch)}"
for p in $PATCHES; do
	patch -s -p1 -d "$W/src" < "$p" || { echo "FAIL: patch $p does not apply" >&2; exit 1; }
done
O4="$W/src/runtime"

# Headers. The public objc/ names and the APSL or LLVM headers that are not in our libc tree are one-line wrappers that include the real file by
# absolute path (read only, nothing copied); everything else is our own text in include/ or libsystem/libc/include.
wrapper() { mkdir -p "$W/inc/$(dirname "$1")"; printf '#include "%s"\n' "$2" > "$W/inc/$1"; }
for h in "$O4"/*.h; do wrapper "objc/$(basename "$h")" "$h"; done
X="$CXX_EXT"
wrapper sys/reason.h "$X/xnu/bsd/sys/reason.h"
wrapper os/reason_private.h "$X/xnu/libkern/os/reason_private.h"
wrapper mach-o/loader.h "$X/xnu/EXTERNAL_HEADERS/mach-o/loader.h"
wrapper mach-o/fat.h "$X/xnu/EXTERNAL_HEADERS/mach-o/fat.h"
wrapper mach-o/nlist.h "$X/xnu/EXTERNAL_HEADERS/mach-o/nlist.h"
wrapper mach-o/getsect.h "$X/cctools/include/mach-o/getsect.h"
wrapper mach-o/ldsyms.h "$X/cctools/include/mach-o/ldsyms.h"
wrapper mach/machine.h "$X/xnu/osfmk/mach/machine.h"
wrapper architecture/byte_order.h "$X/xnu/EXTERNAL_HEADERS/architecture/byte_order.h"
wrapper arm/arch.h "$X/xnu/osfmk/arm/arch.h"
wrapper libkern/OSCacheControl.h "$X/libplatform/include/libkern/OSCacheControl.h"
wrapper objc-shared-cache.h "$X/dyld/include/objc-shared-cache.h"
wrapper Block_private.h "$X/xnu/libkern/libkern/Block_private.h"
wrapper _simple.h "$X/libplatform/private/_simple.h"
wrapper libunwind.h "$X/libunwind/libunwind/include/libunwind.h"
wrapper __libunwind_config.h "$X/libunwind/libunwind/include/__libunwind_config.h"

COMMON=(-arch arm64 -mmacosx-version-min=11.0 -O2 -fPIC -fblocks -DNDEBUG -DDARLING -DPLATFORM_MacOSX -DOBJC_NO_GC
	-DTARGET_OS_IPHONE=0 -DOS_OBJECT_USE_OBJC=0 -D__STDC_NO_ATOMICS__ -D__DARWIN_UNIX03 -w -nostdinc
	-fno-delete-null-pointer-checks -fobjc-legacy-dispatch -fno-objc-msgsend-selector-stubs
	-I "$O4" -I "$W/inc" -I "$HERE/include")
CXXINC=(-nostdinc++ -isystem "$MLDR/libcxx" -isystem "$CXX_EXT/libcxx/include" -I "$CXX_EXT/libcxxabi/include" -I "$CXX_EXT/libdispatch")
SYSINC=(-isystem "$LS/libc/include" -isystem "$RES")

SRCS=(
	maptable.mm hashtable2.mm NSObject.mm objc-accessors.mm objc-auto.mm objc-block-trampolines.mm objc-cache.mm objc-class.mm
	objc-errors.mm objc-exception.mm objc-file.mm objc-initialize.mm objc-layout.mm objc-loadmethod.mm objc-load.mm objc-lockdebug.mm
	objc-opt.mm objc-os.mm objc-references.mm objc-runtime.mm objc-runtime-new.mm objc-sel.mm objc-sel-set.mm objc-sync.mm
	objc-typeencoding.mm objc-weak.mm objc-zalloc.mm Object.mm Protocol.mm
)
ASMS=(
	objc-sel-table.S Messengers.subproj/objc-msg-arm64.S Messengers.subproj/objc-retain-release-helpers-arm64.S
)
OBJS=()
cc_fail() { echo "FAIL compile $1:" >&2; cat "$W/obj/$2.err" >&2; exit 1; }
for s in "${SRCS[@]}"; do
	b="${s//\//__}"
	clang "${COMMON[@]}" -std=gnu++14 -fno-rtti -fno-exceptions -fvisibility-inlines-hidden "${CXXINC[@]}" "${SYSINC[@]}" \
		-x objective-c++ -MD -MF "$W/obj/$b.d" -c "$O4/$s" -o "$W/obj/$b.o" 2> "$W/obj/$b.err" || cc_fail "$s" "$b"
	OBJS+=("$W/obj/$b.o")
done
for s in "${ASMS[@]}"; do
	b="${s//\//__}"
	clang "${COMMON[@]}" "${SYSINC[@]}" -x assembler-with-cpp -MD -MF "$W/obj/$b.d" -c "$O4/$s" -o "$W/obj/$b.o" 2> "$W/obj/$b.err" || cc_fail "$s" "$b"
	OBJS+=("$W/obj/$b.o")
done
clang -arch arm64 -mmacosx-version-min=11.0 -O2 -fPIC -Wall -Wextra -Werror -std=gnu11 -nostdinc "${SYSINC[@]}" \
	-MD -MF "$W/obj/selfstart.d" -c "${SELFSTART:-$HERE/selfstart.c}" -o "$W/obj/selfstart.o" 2> "$W/obj/selfstart.err" || cc_fail selfstart.c selfstart
OBJS+=("$W/obj/selfstart.o")
# libobjc-trampolines.dylib: the block trampolines imp_implementationWithBlock maps, as upstream's runtime/CMakeLists.txt builds it (from
# objc-blocktramps-arm64.S alone; arm64e is not built). libobjc dlopens it by path and remaps its text, so it is not part of libobjc.
clang "${COMMON[@]}" "${SYSINC[@]}" -x assembler-with-cpp -MD -MF "$W/obj/tramps.d" -c "$O4/objc-blocktramps-arm64.S" -o "$W/tramps.o" 2> "$W/obj/tramps.err" \
	|| cc_fail objc-blocktramps-arm64.S tramps

# No header may come from an Xcode SDK; the allowed trees are listed.
python3 -I - "$W/obj" "$SDK" "$W" "$HERE" "$(dirname "${SELFSTART:-$HERE/selfstart.c}")" "$LS/libc/include" "$RES" "$MLDR/libcxx" "$CXX_EXT" <<'PY'
import glob, os, sys
ddir = os.path.realpath(sys.argv[1])
sdk = os.path.realpath(sys.argv[2]) if sys.argv[2] else ""
allowed = tuple(os.path.realpath(p).rstrip("/") + "/" for p in sys.argv[3:])
leaks = []
for df in sorted(glob.glob(os.path.join(ddir, "*.d"))):
    for tok in open(df, encoding="utf-8").read().replace("\\\n", " ").split():
        if tok.endswith(":"):
            continue
        real = os.path.realpath(tok)
        if ".sdk/" in real or (sdk and real.startswith(sdk.rstrip("/") + "/")) or not real.startswith(allowed):
            leaks.append((os.path.basename(df), real))
if leaks:
    sys.exit("FAIL: header outside the allowed trees: %s" % leaks[:10])
PY

clang -arch arm64 -mmacosx-version-min=11.0 -dynamiclib -nostdlib \
	-install_name /usr/lib/libobjc.A.dylib -compatibility_version 1.0.0 -current_version 228.0.0 \
	-Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache \
	-Wl,-sectalign,__DATA,__objc_data,0x1000 \
	-Wl,-unexported_symbols_list,"$W/src/unexported_symbols" \
	-Wl,-interposable_list,"$W/src/interposable.txt" \
	-L"$LS_OUT/tbd" -lSystem -L"$LD_OUT" -ldispatch -L"$CXX_OUT" -lc++.1 \
	"${OBJS[@]}" -o "$OUT/libobjc.A.dylib" 2> "$W/link.err" || { echo "FAIL link libobjc.A.dylib:" >&2; cat "$W/link.err" >&2; exit 1; }
rm -f "$OUT/libobjc-trampolines.dylib"
clang -arch arm64 -mmacosx-version-min=11.0 -dynamiclib -nostdlib \
	-install_name /usr/lib/libobjc-trampolines.dylib -compatibility_version 1.0.0 -current_version 228.0.0 \
	-Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache -L"$LS_OUT/tbd" -lSystem \
	"$W/tramps.o" -o "$OUT/libobjc-trampolines.dylib" 2> "$W/link-tramps.err" || { echo "FAIL link libobjc-trampolines.dylib:" >&2; cat "$W/link-tramps.err" >&2; exit 1; }
codesign -s - -f "$OUT/libobjc-trampolines.dylib" 2> "$W/codesign.err" || { cat "$W/codesign.err" >&2; echo "FAIL codesign libobjc-trampolines.dylib" >&2; exit 1; }
codesign -s - -f "$OUT/libobjc.A.dylib" 2> "$W/codesign.err" || { cat "$W/codesign.err" >&2; echo "FAIL codesign libobjc.A.dylib" >&2; exit 1; }
nm -u "$OUT/libobjc.A.dylib" | awk 'NF{print $NF}' | LC_ALL=C sort -u > "$W/imports.txt"
nm -gU "$OUT/libobjc.A.dylib" | awk '{print $3}' | LC_ALL=C sort -u > "$W/exports.txt"
echo "built $OUT/libobjc.A.dylib (${#OBJS[@]} objects, $(wc -l < "$W/imports.txt" | tr -d ' ') imports, $(wc -l < "$W/exports.txt" | tr -d ' ') exports)"
