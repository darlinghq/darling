#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Build the PIC macOS 10.5 PowerPC guest wrapper /usr/lib/native/libdarling-m68k.dylib
# over the m68k host-library bridge stub object (m68k_bridge_stub.o).
# Usage: build_m68k_dylib.sh [OUT] [BRIDGE_STUB_OBJ] [LIBSYSTEM_DYLIB]
# Exit 77 when required toolchain binaries or bridge/libSystem inputs are absent.
set -euo pipefail
export LC_ALL=C

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../../.." && pwd)
PPC_PREFIX=${PPC_PREFIX:-$ROOT/build-macos/toolchain/prefix}
OUT=${1:-${OUT:-$PWD}}
BRIDGE_STUB_OBJ=${2:-${BRIDGE_STUB_OBJ:-}}
LIBSYSTEM_DYLIB=${3:-${LIBSYSTEM_DYLIB:-}}

GCC="$PPC_PREFIX/bin/powerpc-apple-darwin8-gcc"
AS="$PPC_PREFIX/bin/powerpc-apple-darwin8-as"
LD="$PPC_PREFIX/bin/powerpc-apple-darwin8-ld"
NM="$PPC_PREFIX/bin/powerpc-apple-darwin8-nm"

for tool in "$GCC" "$AS" "$LD" "$NM"; do
	if [ ! -x "$tool" ]; then
		echo "SKIPPED: build_m68k_dylib, missing $tool (set PPC_PREFIX)"
		exit 77
	fi
done
for cmd in otool shasum; do
	if ! command -v "$cmd" > /dev/null 2>&1; then
		echo "SKIPPED: build_m68k_dylib, missing $cmd"
		exit 77
	fi
done
if [ -z "$BRIDGE_STUB_OBJ" ] || [ ! -f "$BRIDGE_STUB_OBJ" ]; then
	echo "SKIPPED: build_m68k_dylib, missing BRIDGE_STUB_OBJ"
	exit 77
fi
if [ -z "$LIBSYSTEM_DYLIB" ] || [ ! -f "$LIBSYSTEM_DYLIB" ]; then
	echo "SKIPPED: build_m68k_dylib, missing LIBSYSTEM_DYLIB"
	exit 77
fi

L="$ROOT/src/frameworks/Carbon/LaunchCFMApp"
M="$ROOT/src/startup/mldr/emu/m68k"
ALIGN=${CFM_HOST_ALIGN:-$(sed -n 's/^.*set(CFM_HOST_ALIGN \([^)]*\)).*/\1/p' "$M/CMakeLists.txt")}
[ -n "$ALIGN" ] || { echo "FAIL: no CFM_HOST_ALIGN"; exit 1; }

mkdir -p "$OUT"
DYLIB="$OUT/libdarling-m68k.dylib"

"$GCC" -std=gnu11 -ffreestanding -O2 -fPIC -Wall -Wextra -Werror \
	-DCFM_M68K_REGION_ALIGN="$ALIGN" \
	-Dfprintf=darling_imp_fprintf \
	-Dgetenv=darling_imp_getenv \
	-Dlocaltime_r=darling_imp_localtime_r \
	-Dstrtoul=darling_imp_strtoul \
	-Dtime=darling_imp_time \
	-I"$ROOT/tests/mldr/ppc_check" -I"$L" -I"$M" -I"$M/macos" \
	-I"$ROOT/src/frameworks/Carbon/Classic" \
	-c "$L/cfm_m68k_stub.c" -o "$OUT/cfm_m68k_stub.o"

"$AS" -arch ppc "$HERE/dylib_imports.s" -o "$OUT/dylib_imports.o"
"$AS" -arch ppc "$HERE/dylib_gpr.s" -o "$OUT/dylib_gpr.o"

# Target 10.5 so nightly PPC dyld does not reject LC_DYLD_INFO_ONLY.
"$LD" -dylib -arch ppc \
	-macosx_version_min 10.5 \
	-compatibility_version 1.0.0 \
	-current_version 1.0.0 \
	-install_name /usr/lib/native/libdarling-m68k.dylib \
	-exported_symbols_list "$HERE/dylib_exports.txt" \
	-o "$DYLIB" \
	"$OUT/cfm_m68k_stub.o" "$OUT/dylib_imports.o" "$OUT/dylib_gpr.o" \
	"$BRIDGE_STUB_OBJ" "$LIBSYSTEM_DYLIB"

header=$(otool -hv "$DYLIB")
awk '$1 == "MH_MAGIC" && $2 == "PPC" && $3 == "ALL" && $5 == "DYLIB" { ok = 1 } END { exit !ok }' <<< "$header" || {
	echo "FAIL: unexpected Mach-O header: $header"
	exit 1
}

loadcmds=$(otool -l "$DYLIB")
if grep -q 'LC_DYLD_INFO' <<< "$loadcmds"; then
	echo "FAIL: unexpected LC_DYLD_INFO in $DYLIB"
	exit 1
fi
awk '
	$1 == "cmd" { cmd = $2; next }
	cmd == "LC_ID_DYLIB" && $1 == "name" && $2 == "/usr/lib/native/libdarling-m68k.dylib" { id_name = 1 }
	cmd == "LC_ID_DYLIB" && $1 == "current" && $2 == "version" && $3 == "1.0.0" { id_cur = 1 }
	cmd == "LC_ID_DYLIB" && $1 == "compatibility" && $2 == "version" && $3 == "1.0.0" { id_compat = 1 }
	cmd == "LC_VERSION_MIN_MACOSX" && $1 == "version" && $2 == "10.5" { minver = 1 }
	END { exit !(id_name && id_cur && id_compat && minver) }
' <<< "$loadcmds" || {
	echo "FAIL: unexpected LC_ID_DYLIB or LC_VERSION_MIN_MACOSX in $DYLIB"
	exit 1
}

want_exports=$(sort "$HERE/dylib_exports.txt" | tr '\n' ' ' | sed 's/ $//')
got_exports=$("$NM" -gU "$DYLIB" | awk '{print $3}' | sort | tr '\n' ' ' | sed 's/ $//')
[ "$got_exports" = "$want_exports" ] || {
	echo "FAIL: exports mismatch: got [$got_exports] want [$want_exports]"
	exit 1
}

want_undef="___stderrp _fprintf _getenv _localtime_r _strtoul _time"
got_undef=$("$NM" -u "$DYLIB" | tr -d ' ' | sort | tr '\n' ' ' | sed 's/ $//')
[ "$got_undef" = "$want_undef" ] || {
	echo "FAIL: undefined symbols mismatch: got [$got_undef] want [$want_undef]"
	exit 1
}

echo "PASS build_m68k_dylib"
shasum -a 256 "$DYLIB"
