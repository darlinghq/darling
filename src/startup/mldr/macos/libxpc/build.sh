#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# usage: FW_BASE=... LIBXPC_SRC=... build.sh OUTDIR
# builds the object part of Darling's libxpc for arm64 (no connections, no launchd, no Mach messages).
#   LIBXPC_SRC: a checkout of darlinghq/darling-libxpc at Darling's pin (read only here).
#   FW_BASE: has sdk/ (a Darling-only header tree), lib/libSystem.tbd and root/usr/lib (libobjc, libdispatch, libc++abi).
#   writes OUTDIR/libxpc.dylib (install name /usr/lib/system/libxpc.dylib), OUTDIR/libxpc.dylib.txt, and prints the sha256.
set -eu
[ $# = 1 ] || { sed -n '3,6s/^# *//p' "$0" >&2; exit 2; }
: "${FW_BASE:?set FW_BASE (see the comment at the top)}" "${LIBXPC_SRC:?set LIBXPC_SRC to a darling-libxpc checkout}"
HERE="$(cd "$(dirname "$0")" && pwd)"; B="$FW_BASE"; O="$1"; X="$LIBXPC_SRC"; SDK="$B/sdk"
S="$SDK/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk"; RD="$B/root/usr/lib"
mkdir -p "$O/obj"
# the real object files of the pin. Not built: connection, launchd, pipe, service*, bundle, event, activity, misc, runtime, serialization, plist
# (they are the ones that use Mach messages, bootstrap or launchd), endpoint (bootstrap_look_up in xpc_endpoint_create_bs_named), and fd (needs fileport_*, not in libSystem).
SRCS="base type array bool data date double dictionary error int64 null string uint64 uuid util pointer mach_send mach_recv shmem"
CC=(clang -arch arm64 -mmacosx-version-min=11.0 -nostdinc -fblocks -fPIC -fvisibility=hidden -fobjc-runtime=macosx-11.0 -fno-objc-arc -w
	-D__DARWIN_UNIX03 -D__XPC_BUILDING_XPC__ -D__XPC_PROJECT_BUILD__ -DDARLING -D_DARWIN_C_SOURCE
	-include "$X/internal-include/xpc/prefix.h" -I"$X/include" -I"$X/internal-include" -I"$SDK/basic-headers"
	-isystem "$(clang -print-resource-dir)/include" -isystem "$S/usr/include" -I"$SDK/framework-include" -I"$SDK/framework-private-include")
OBJS=()
for f in $SRCS; do "${CC[@]}" -c "$X/src/$f.m" -o "$O/obj/$f.o"; OBJS+=("$O/obj/$f.o"); done
for f in os_object_root connection_shim; do "${CC[@]}" -c "$HERE/$f.m" -o "$O/obj/$f.o"; OBJS+=("$O/obj/$f.o"); done
"${CC[@]}" -x c -c "$HERE/loud.c" -o "$O/obj/loud.o"; OBJS+=("$O/obj/loud.o")
# the init switch is ignored for arm64; nothing here needs an initialiser (the global objects are static data).
clang -arch arm64 -mmacosx-version-min=11.0 -dynamiclib -nostdlib -Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache \
	-install_name /usr/lib/system/libxpc.dylib -current_version 1.0.0 -compatibility_version 1.0.0 \
	"${OBJS[@]}" "$B/lib/libSystem.tbd" "$RD/libobjc.A.dylib" "$RD/libdispatch.dylib" "$RD/libc++abi.dylib" -o "$O/libxpc.dylib"
H="$(shasum -a 256 "$O/libxpc.dylib" | cut -d' ' -f1)"
{ echo "source darling-libxpc $(git -C "$X" rev-parse HEAD 2> /dev/null || echo unknown)"; echo "command build.sh"; echo "sha256 $H"; } > "$O/libxpc.dylib.txt"
echo "$H"
