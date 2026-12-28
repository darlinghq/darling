#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Compiles darling-dyld's loader sources (APSL, read-only input, never copied) for arm64 macOS; writes only to $WORK.
# Env: EXT (dir with xnu/, libplatform/, duct/include), DYLD_SRC, WORK, SDK, STAGE 0,2,3,4 (1 unused; 0 SDK only, 2 +wrappers, 3 +stubs, 4 compile+link surface).
set -euo pipefail

DYLD_SRC=${DYLD_SRC:-$HOME/src/darling-dyld}
EXT=${EXT:?set EXT to a dir with xnu/, libplatform/ and duct/include/CrashReporterClient.h}
WORK=${WORK:-$(mktemp -d)}
STAGE=${STAGE:-4}
SDK=${SDK:-$(xcrun --sdk macosx --show-sdk-path)}
SHIM=$WORK/shim
mkdir -p "$SHIM" "$WORK/obj"
for d in "$DYLD_SRC" "$EXT/xnu" "$EXT/libplatform"; do echo "rev $d $(git -C "$d" rev-parse HEAD 2>/dev/null || echo unknown)"; done

# wrapper SHIMPATH TARGET: shim header that includes the real header by absolute path
wrapper() {
	mkdir -p "$SHIM/$(dirname "$1")"
	printf '#include "%s"\n' "$2" > "$SHIM/$1"
}
X=$EXT/xnu
P=$EXT/libplatform
if [ "$STAGE" -ge 2 ]; then
wrapper System/sys/codesign.h "$X/bsd/sys/codesign.h"
wrapper System/sys/csr.h "$X/bsd/sys/csr.h"
wrapper System/sys/reason.h "$X/bsd/sys/reason.h"
wrapper System/sys/content_protection.h "$X/bsd/sys/content_protection.h"
wrapper System/sys/kdebug.h "$X/bsd/sys/kdebug.h"
wrapper System/sys/mman.h "$X/bsd/sys/mman.h"
wrapper System/machine/cpu_capabilities.h "$X/osfmk/machine/cpu_capabilities.h"
wrapper System/arm/cpu_capabilities.h "$X/osfmk/arm/cpu_capabilities.h"
wrapper System/kern/cs_blobs.h "$X/osfmk/kern/cs_blobs.h"
wrapper sys/kdebug_private.h "$X/bsd/sys_private/kdebug_private.h"
wrapper _simple.h "$P/private/_simple.h"
wrapper os/lock_private.h "$P/private/os/lock_private.h"
wrapper os/once_private.h "$P/private/os/once_private.h"
wrapper CrashReporterClient.h "$EXT/duct/include/CrashReporterClient.h"
fi

if [ "$STAGE" -ge 3 ]; then

# stub NAME BODY: hand-written declarations (our own values) for headers with no readable source
stub() {
	mkdir -p "$SHIM/$(dirname "$1")"
	printf '#pragma once\n#include <stdint.h>\n#include <stddef.h>\n#ifdef __cplusplus\nextern "C" {\n#endif\n%b\n#ifdef __cplusplus\n}\n#endif\n' "$2" > "$SHIM/$1"
}
stub libamfi.h '#define AMFI_DYLD_INPUT_PROC_IN_SIMULATOR 0x1\n#define AMFI_DYLD_INPUT_PROC_HAS_RESTRICT_SEG 0x2\n#define AMFI_DYLD_INPUT_PROC_IS_ENCRYPTED 0x4\n#define AMFI_DYLD_OUTPUT_ALLOW_AT_PATH 0x1\n#define AMFI_DYLD_OUTPUT_ALLOW_PATH_VARS 0x2\n#define AMFI_DYLD_OUTPUT_ALLOW_CUSTOM_SHARED_CACHE 0x4\n#define AMFI_DYLD_OUTPUT_ALLOW_FALLBACK_PATHS 0x8\n#define AMFI_DYLD_OUTPUT_ALLOW_PRINT_VARS 0x10\n#define AMFI_DYLD_OUTPUT_ALLOW_FAILED_LIBRARY_INSERTION 0x20\n#define AMFI_DYLD_OUTPUT_ALLOW_LIBRARY_INTERPOSING 0x40\nint amfi_check_dyld_policy_self(uint64_t input_flags, uint64_t* output_flags);'
stub sandbox/private.h 'typedef int sandbox_filter_type;\n#define SANDBOX_FILTER_PATH 1\n#define SANDBOX_CHECK_NO_REPORT 2\nint sandbox_check(int pid, const char* op, sandbox_filter_type t, ...);'
stub corecrypto/ccdigest.h 'struct ccdigest_info { size_t output_size; };\n#define ccdigest_di_decl(di, name) uint8_t name[512]\n#define ccdigest_di_clear(di, name) ((void)0)\n#define CCSHA1_OUTPUT_SIZE 20\nvoid ccdigest_init(const struct ccdigest_info*, void*);\nvoid ccdigest_update(const struct ccdigest_info*, void*, size_t, const void*);\nvoid ccdigest_final(const struct ccdigest_info*, void*, uint8_t*);'
stub corecrypto/ccsha1.h '#include "ccdigest.h"\nconst struct ccdigest_info* ccsha1_di(void);'
stub corecrypto/ccsha2.h '#include "ccdigest.h"\n#define CCSHA256_OUTPUT_SIZE 32\n#define CCSHA384_OUTPUT_SIZE 48\nconst struct ccdigest_info* ccsha256_di(void);\nconst struct ccdigest_info* ccsha384_di(void);'
stub libc_private.h '#include <sys/stat.h>\nint open_with_subsystem(const char*, int);\nint stat_with_subsystem(const char*, struct stat*);\nvoid abort_report_np(const char*, ...);'
stub subsystem.h ''
stub os/base_private.h ''
fi

SRCS="src/dyld2.cpp src/dyldAPIs.cpp src/dyld_debugger.cpp src/dyldInitialization.cpp src/dyldLock.cpp
src/dyldNew.cpp src/ImageLoader.cpp src/ImageLoaderMachOCompressed.cpp src/ImageLoaderMachOClassic.cpp
src/ImageLoaderMachO.cpp src/ImageLoaderMegaDylib.cpp src/dyldExceptions.c src/glue.c dyld3/BootArgs.cpp
dyld3/ClosureBuilder.cpp dyld3/Closure.cpp dyld3/ClosureFileSystemNull.cpp dyld3/ClosureFileSystemPhysical.cpp
dyld3/ClosureWriter.cpp dyld3/Tracing.cpp dyld3/Loading.cpp dyld3/Diagnostics.cpp dyld3/SharedCacheRuntime.cpp
dyld3/shared-cache/DyldSharedCache.cpp dyld3/MachOAnalyzer.cpp dyld3/MachOAnalyzerSet.cpp dyld3/MachOFile.cpp
dyld3/MachOLoaded.cpp dyld3/PathOverrides.cpp dyld3/RootsChecker.cpp"
INC="-I$SHIM -I$DYLD_SRC/launch-cache -I$DYLD_SRC -I$DYLD_SRC/include -I$DYLD_SRC/include/mach-o -I$DYLD_SRC/dyld3/shared-cache -I$DYLD_SRC/dyld3 -I$DYLD_SRC/src"
# bridgeos is gone from this SDK's Availability.h; inDenyList sits in a branch Darling compiles out
DEFS="-DBUILDING_DYLD=1 -DPRIVATE=1 -DHAVE_STDINT_H=1 -D_LIBCPP_NO_EXCEPTIONS=1 -D__API_AVAILABLE_PLATFORM_bridgeos(x)=bridgeos,introduced=x -D__API_UNAVAILABLE_PLATFORM_bridgeos=bridgeos,unavailable -DinDenyList(x)=false"

PRE=""; [ "$STAGE" -ge 3 ] && PRE="-include libc_private.h"
MODE=-c; [ "$STAGE" -lt 4 ] && MODE=-fsyntax-only
ok=0; objs=""; errs=0; bad=0
for f in $SRCS; do
	n=${f//\//_}
	case $f in
	*.c) std="-x c -std=gnu11" ;;
	*) std="-x c++ -std=c++17 -fno-rtti" ;;
	esac
	# shellcheck disable=SC2086
	if clang -arch arm64 -isysroot "$SDK" -mmacosx-version-min=11.0 $std $MODE -ferror-limit=0 -O2 -fPIC -fno-stack-check -w $DEFS \
		$PRE $INC "$DYLD_SRC/$f" -o "$WORK/obj/$n.o" 2> "$WORK/$n.err"; then
		ok=$((ok + 1)); objs="$objs $WORK/obj/$n.o"
	else
		bad=$((bad + 1))
	fi
	errs=$((errs + $(grep -c 'error:' "$WORK/$n.err" || true)))
done
echo "stage $STAGE: $ok of $(echo "$SRCS" | wc -w) sources clean, $bad with errors, $errs error lines"
[ "$STAGE" -lt 4 ] && exit 0
# the undefined-symbol list below covers only the sources that compiled
[ "$bad" -gt 0 ] && echo "partial: $bad failed"
# shellcheck disable=SC2086
ld -r -arch arm64 $objs -o "$WORK/dyld_all.o"
nm -u "$WORK/dyld_all.o" | sed 's/^ *//' | sort -u > "$WORK/undefined.txt"
echo "undefined symbols after ld -r: $(wc -l < "$WORK/undefined.txt") (list: $WORK/undefined.txt)"
echo "work dir: $WORK"
