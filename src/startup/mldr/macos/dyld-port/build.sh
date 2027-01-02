#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds the guest dyld ($OUT/dyld) from the sources fetch.sh pins plus our patches and rt/. Everything else goes to $OUT/dyld-build.
# Env: GUEST_ARCH (arm64 or x86_64), EXT (build-macos/dyld/ext), OUT (build-macos/dyld/out), JOBS (4), ONLY=compile|link, HDRS=darling|sdk, SDK (HDRS=sdk only).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
EXT="${EXT:-$REPO/build-macos/dyld/ext}"
GUEST_ARCH="${GUEST_ARCH:-arm64}" # x86_64: the dyld of a guest that an emulator runs
export GUEST_ARCH
case "$GUEST_ARCH" in arm64) ;; x86_64) OUT="${OUT:-$REPO/build-macos/dyld/out-x86_64}" ;; *) echo "GUEST_ARCH is arm64 or x86_64"; exit 64 ;; esac
OUT="${OUT:-$REPO/build-macos/dyld/out}"
SDK="${SDK:-$(xcrun --sdk macosx --show-sdk-path)}" # HDRS=darling uses it only to grep the objects for SDK paths
JOBS="${JOBS:-4}"
ONLY="${ONLY:-link}"
. "$HERE/../host/host_arch.sh"
require_host_arch arm64 "the guest dyld is built on an arm64 Mac"
. "$HERE/../libsystem/libc/shared_cache.sh"
refuse_shared "$OUT" "$OUT/dyld-build"
mkdir -p "$OUT"
# the only place this script deletes in: a directory it created, named dyld-build, carrying a marker file
W="$OUT/dyld-build"
if [ ! -e "$W/.dyld-build" ]; then
	[ ! -e "$W" ] || [ -z "$(ls -A "$W")" ] || { echo "FAIL: $W exists without its marker; move it away"; exit 1; }
	mkdir -p "$W"; : > "$W/.dyld-build"
fi
[ "$(basename "$W")" = dyld-build ] || exit 1
"$HERE/fetch.sh" "$EXT" > "$W/fetch.log" 2>&1 || { cat "$W/fetch.log"; exit 1; }

mkdir -p "$W/obj" "$W/shim"
SRC="$W/src"
# a fresh patched copy each run: the patches are the only change to the fetched sources
for d in "$W/src.partial" "$W/src"; do [ ! -d "$d" ] || chmod -R u+w "$d"; done
rm -rf "$W/src.partial" "$W/src"
copy_tree "$EXT/dyld" "$W/src.partial"
for p in "$HERE"/patches/*.patch; do [ -e "$p" ] && patch -s -p1 -d "$W/src.partial" < "$p"; done
mv "$W/src.partial" "$SRC"

# wrapper SHIMPATH TARGET: a header that includes the real one by absolute path (read only, nothing copied)
wrapper() { mkdir -p "$W/shim/$(dirname "$1")"; printf '#include "%s"\n' "$2" > "$W/shim/$1"; }
X="$EXT/xnu"; P="$EXT/libplatform"
wrapper System/sys/codesign.h "$X/bsd/sys/codesign.h"
wrapper System/sys/csr.h "$X/bsd/sys/csr.h"
wrapper System/sys/reason.h "$X/bsd/sys/reason.h"
wrapper System/sys/content_protection.h "$X/bsd/sys/content_protection.h"
wrapper System/sys/kdebug.h "$X/bsd/sys/kdebug.h"
wrapper System/sys/mman.h "$X/bsd/sys/mman.h"
wrapper System/machine/cpu_capabilities.h "$X/osfmk/machine/cpu_capabilities.h"
wrapper System/arm/cpu_capabilities.h "$X/osfmk/arm/cpu_capabilities.h"
wrapper System/i386/cpu_capabilities.h "$X/osfmk/i386/cpu_capabilities.h"
wrapper machine/cpu_capabilities.h "$X/osfmk/machine/cpu_capabilities.h"
wrapper System/kern/cs_blobs.h "$X/osfmk/kern/cs_blobs.h"
wrapper sys/kdebug_private.h "$X/bsd/sys_private/kdebug_private.h"
wrapper _simple.h "$P/private/_simple.h"
wrapper os/atomic_private.h "$X/libkern/os/atomic_private.h"
wrapper os/atomic_private_arch.h "$X/libkern/os/atomic_private_arch.h"
wrapper os/atomic_private_impl.h "$X/libkern/os/atomic_private_impl.h"
wrapper os/base_private.h "$X/libkern/os/base_private.h"
wrapper os/tsd.h "$X/libsyscall/os/tsd.h"
wrapper os/lock_private.h "$P/private/os/lock_private.h"
wrapper os/once_private.h "$P/private/os/once_private.h"
[ "$GUEST_ARCH" != x86_64 ] || wrapper os/alloc_once_private.h "$EXT/libsystem/alloc_once_private.h"

SRCS="src/dyld2.cpp src/dyldAPIs.cpp src/dyld_debugger.cpp src/dyldInitialization.cpp src/dyldLock.cpp
src/dyldNew.cpp src/ImageLoader.cpp src/ImageLoaderMachOCompressed.cpp src/ImageLoaderMachOClassic.cpp
src/ImageLoaderMachO.cpp src/ImageLoaderMegaDylib.cpp src/dyldExceptions.c src/glue.c dyld3/BootArgs.cpp
dyld3/ClosureBuilder.cpp dyld3/Closure.cpp dyld3/ClosureFileSystemNull.cpp dyld3/ClosureFileSystemPhysical.cpp
dyld3/ClosureWriter.cpp dyld3/Tracing.cpp dyld3/Loading.cpp dyld3/Diagnostics.cpp dyld3/DarlingCollectMissing.cpp
dyld3/SharedCacheRuntime.cpp dyld3/shared-cache/DyldSharedCache.cpp dyld3/MachOAnalyzer.cpp dyld3/MachOAnalyzerSet.cpp
dyld3/MachOFile.cpp dyld3/MachOLoaded.cpp dyld3/PathOverrides.cpp dyld3/RootsChecker.cpp
src/dyldStartup.S src/start_glue.S version.c"
[ "$GUEST_ARCH" = arm64 ] || SRCS="$SRCS src/stub_binding_helper.S" # the lazy binder of x86_64 programs
INC=(-I"$HERE/shim" -I"$W/shim" -I"$SRC/launch-cache" -I"$SRC" -I"$SRC/include" -I"$SRC/include/mach-o"
	-I"$SRC/dyld3/shared-cache" -I"$SRC/dyld3" -I"$SRC/src")
# bridgeos is gone from this SDK's Availability.h; inDenyList sits in a branch Darling compiles out
DEFS=(-DDARLING=1 -DBUILDING_DYLD=1 -DPRIVATE=1 -DHAVE_STDINT_H=1 -D_LIBCPP_NO_EXCEPTIONS=1 -D_LIBCPP_HAS_NO_LIBRARY_ALIGNED_ALLOCATION=1
	"-D__API_AVAILABLE_PLATFORM_bridgeos(x)=bridgeos,introduced=x" "-D__API_UNAVAILABLE_PLATFORM_bridgeos=bridgeos,unavailable" "-DinDenyList(x)=false")
# HDRS=darling: Darling's own header tree (sysroot.py) instead of the Xcode SDK; the compiler's own headers stay
RES="$(clang -print-resource-dir)/include"
if [ "${HDRS:-darling}" = darling ]; then
	python3 -I "$HERE/sysroot.py" "$EXT" "$W/sysroot" > "$W/sysroot.log"
	SYSINC=(-nostdinc -isystem "$W/sysroot/usr/include" -isystem "$RES")
else
	SYSINC=(-isysroot "$SDK" -I"$HERE/shim-sdk")
fi
CF=(-arch $GUEST_ARCH -mmacosx-version-min=11.0 -O2 -fPIC -fno-stack-check -w -ferror-limit=0)

compile_one() {
	local f="$1" n="${1//\//_}"
	local std
	case "$f" in
	*.c) std=(-x c -std=gnu11 -include libc_private.h) ;;
	*.S) std=(-x assembler-with-cpp) ;;
	*) std=(-x c++ -std=c++17 -nostdinc++ -isystem "$EXT/libcxx/include" -fno-rtti -include CrashReporterClient.h -include libc_private.h) ;;
	esac
	clang "${CF[@]}" "${DEFS[@]}" "${std[@]}" "${INC[@]}" "${SYSINC[@]}" -MD -MF "$W/obj/$n.d" -c "$SRC/$f" -o "$W/obj/$n.o" 2> "$W/obj/$n.err" || { echo "FAIL $f"; return 1; }
}

# Runtime sets (rt, plat, abi, cxx, unw): each source builds into $W/obj/<set>_<file>.o
CXXI=(-nostdinc++ -isystem "$EXT/libcxx/include")
RT_FLAGS=(-arch $GUEST_ARCH -mmacosx-version-min=11.0 -O2 -fPIC -w -ffreestanding -fno-builtin -fno-stack-protector)
rt_one() { # label kind src extra-flags...
	local label="$1" kind="$2" src="$3"; shift 3
	local n="${label}_$(basename "$src")"
	local std
	case "$kind" in
	c) std=(-x c -std=gnu11) ;;
	S) std=(-x assembler-with-cpp) ;;
	cxx) std=(-x c++ -std=c++23 "${CXXI[@]}") ;;
	esac
	clang "${RT_FLAGS[@]}" "${std[@]}" "$@" "${SYSINC[@]}" -MD -MF "$W/obj/$n.d" -c "$src" -o "$W/obj/$n.o" 2> "$W/obj/$n.err" || { echo "FAIL $label $src"; return 1; }
}
ABI="$EXT/libcxxabi"; UNW="$EXT/libunwind"; PLAT="$EXT/libplatform"
. "$HERE/cxxrt-sources.sh"
throttle() { while [ "$(jobs -r | wc -l)" -ge "$JOBS" ]; do sleep 0.2; done; }
# libpthread's own start of the main thread (_pthread_set_self), which libSystem expects from the dyld. Only for an emulated
# guest: an arm64 guest runs on the host's thread and must leave its thread register alone.
rt_pthread() {
	local T="$EXT/libpthread-main"
	rt_one rt c "$HERE/rt/rt_pthread.c"
	rt_one rt c "$T/src/pthread.c" -Wno-error=int-conversion -ffunction-sections -DVARIANT_DYLD=1 -DDARLING=1 -DPRIVATE=1 -D__LIBC__ -D__DARWIN_UNIX03=1 -D__DARWIN_64_BIT_INO_T=1 \
		-D__DARWIN_NON_CANCELABLE=1 -D_FORTIFY_SOURCE=0 -D__PTHREAD_BUILDING_PTHREAD__=1 -D__PTHREAD_EXPOSE_INTERNALS__ -D__POSIX_LIB__ \
		-I"$T/src" -I"$T/src/resolver" -I"$T/private" -I"$T/include" -I"$T" -I"$W/shim" -I"$X/libsyscall" -I"$PLAT/private" -I"$PLAT/include"
}
rt_all() {
	[ "$GUEST_ARCH" = arm64 ] || { throttle; rt_pthread & }
	for f in rt_libc rt_sys rt_mach; do throttle; rt_one rt c "$HERE/rt/$f.c" & done
	for f in string_io getenv; do
		throttle; rt_one plat c "$PLAT/src/simple/$f.c" -I"$W/shim" -I"$PLAT/internal" -I"$PLAT/private" -I"$PLAT/include" -I"$PLAT/src/string" & done
	for f in "${CXXRT_ABI_SRCS[@]}"; do
		throttle; rt_one abi cxx "$ABI/src/$f.cpp" "${CXXRT_ABI_FLAGS[@]}" -D_LIBCXXABI_HAS_NO_THREADS=1 &
	done
	throttle; rt_one cxx cxx "$EXT/libcxx/src/stdexcept.cpp" "${CXXRT_STDEXCEPT_FLAGS[@]}" &
	for f in "${CXXRT_UNW_SRCS[@]}"; do
		local k=cxx; case "$f" in *.c) k=c ;; *.S) k=S ;; esac
		throttle; rt_one unw "$k" "$UNW/libunwind/src/$f" "${CXXRT_UNW_FLAGS[@]}" -D_LIBUNWIND_HAS_NO_THREADS=1 &
	done
	wait
}
rm -f "$W"/obj/*.o "$W"/obj/*.err "$W"/obj/*.d
for f in $SRCS; do
	compile_one "$f" &
	while [ "$(jobs -r | wc -l)" -ge "$JOBS" ]; do sleep 0.2; done
done
wait
rt_all
# archives, as Darling links them: a member is pulled only for a symbol dyld's own glue.c and dyldExceptions.c lack
for set in rt plat abi cxx unw; do rm -f "$W/lib$set.a"; libtool -static -o "$W/lib$set.a" "$W"/obj/${set}_*.o 2>/dev/null; done
fail=0
for f in $SRCS; do [ -e "$W/obj/${f//\//_}.o" ] || { echo "no object: $f"; fail=1; }; done
errs=$(cat "$W"/obj/*.err | grep -c 'error:' || true)
[ "$errs" = 0 ] || fail=1
if [ "${HDRS:-darling}" = darling ] && grep -l -F -e '.sdk/' -e "$SDK/" "$W"/obj/*.d > "$W/sdk-leak.txt" 2>/dev/null; then
	echo "FAIL: these objects read Xcode SDK headers:"; cat "$W/sdk-leak.txt"; exit 1
fi
# the dyld binary is APSL: no object may include a header from outside rt/, shim*/, the fetched tree, our build dir or the compiler
others=$(cat "$W"/obj/*.d | tr ' \\' '\n\n' | grep '^/' | sort -u | grep -v -F -e "$HERE/rt/" -e "$HERE/shim/" -e "$HERE/shim-sdk/" -e "$EXT/" -e "$W/" -e "$RES/" -e "$SDK/" || true)
[ -z "$others" ] || { echo "FAIL: headers from outside the allowed trees are compiled into dyld:"; echo "$others"; exit 1; }
echo "compile: $errs error lines, $(ls "$W"/obj/*.o | wc -l) objects"
[ "$fail" = 0 ] || exit 1
[ "$ONLY" = compile ] && exit 0
# a dylinker at 0x1fe00000 with its own chained fixups, as Darling links it; no dylib dependencies
clang -arch $GUEST_ARCH -nostdlib -mmacosx-version-min=11.0 -Wl,-dylinker -Wl,-dead_strip -Wl,-data_const -Wl,-e,__dyld_start \
	-Wl,-fixup_chains -Wl,-image_base,0x1fe00000 -Wl,-exported_symbols_list,"$SRC/src/dyld.exp" "$W"/obj/src_*.o "$W"/obj/dyld3_*.o "$W"/obj/version.c.o "$W"/lib*.a -o "$OUT/dyld" 2> "$W/link.err" || {
	grep -c 'Undefined symbols\|^  "' "$W/link.err" || true; head -80 "$W/link.err"; exit 1; }
echo "linked $OUT/dyld"

