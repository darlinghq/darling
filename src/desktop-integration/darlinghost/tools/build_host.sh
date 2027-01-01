#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds dh-provider and dh-run for one host arch, compiling the machsrv library sources itself (machsrv's own build.sh hardcodes arm64
# and is untouched). Usage: build_host.sh ARCH OUTDIR [EXTRA_CFLAGS...]   ARCH: arm64, x86_64, or "host" for $HOST_ARCH from the
# host_arch.sh seam (an explicit arch is for cross builds, e.g. x86_64 run under Rosetta)   e.g. build_host.sh host /tmp/o -fsanitize=address
set -euo pipefail
[ $# -ge 2 ] || { echo "usage: build_host.sh ARCH OUTDIR [EXTRA_CFLAGS...]" >&2; exit 2; }
ARCH=$1 OUT=$2; shift 2
HERE="$(cd "$(dirname "$0")/.." && pwd)"
. "$HERE/../../startup/mldr/macos/host/host_arch.sh"
[ "$ARCH" = host ] && ARCH=$HOST_ARCH
case "$ARCH" in arm64 | x86_64) ;; *) echo "build_host.sh: bad arch $ARCH" >&2; exit 2 ;; esac
MS="$HERE/../../startup/mldr/macos/machsrv"
mkdir -p "$OUT"
CF=(-arch "$ARCH" -O2 -Wall -Wextra -Werror -I"$HERE/include" -I"$HERE/provider" -I"$MS" "$@")
mkdir -p "$OUT/obj"
KIND_DEF=(); KIND_OBJ=(); KIND_FW=()
# audio: the engine over CoreAudio, and the region helper every kind with shared memory needs
AU="$HERE/provider/audio"
for f in "$AU"/dh_audio_{channel,engine,device,devinfo}.c; do
	o="$OUT/obj/$(basename "$f").o"; clang "${CF[@]}" -I"$AU" -c "$f" -o "$o"; KIND_OBJ+=("$o")
done
KIND_DEF+=(-DDH_KIND_AUDIO); KIND_FW+=(-framework CoreAudio -framework AudioToolbox)

clang "${CF[@]}" ${KIND_DEF[@]+"${KIND_DEF[@]}"} "$HERE/provider/dh_provider.c" "$HERE/provider/dh_bootstrap_raw.c" "$HERE/provider/dh_region.c" ${KIND_OBJ[@]+"${KIND_OBJ[@]}"} ${KIND_FW[@]+"${KIND_FW[@]}"} -o "$OUT/dh-provider"
clang "${CF[@]}" "$HERE/provider/dh_run.c" "$HERE/provider/dh_bootstrap_raw.c" \
	"$MS/machsrv.c" "$MS/xpc_lookup.c" "$MS/xpc_dict.c" "$MS/proxy.c" -o "$OUT/dh-run"
for b in dh-provider dh-run; do codesign -s - -f "$OUT/$b"; done
echo "built $OUT/dh-provider $OUT/dh-run ($ARCH)"
