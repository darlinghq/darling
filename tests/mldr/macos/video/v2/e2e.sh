#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# V2 end to end: a small guest over dh_ring.h, dh_bell.h and dh_client_region talks to the real channel core, vdec_ctl.m, vdec_rings.c, the
# engine and VideoToolbox, and every frame it copies out of a slot must equal `vref reader`: clip a three times (FORMAT records between them), and clips a, c, a (a size change), in
# NV12 (420v) and BGRA, with three slots and a 64 KiB ring, so that the ring fills and wraps and the slots run out (the test counts all
# three, and fails if one did not happen). A flood of release doorbells runs beside it, with no time limit.
# Usage: e2e.sh ARCH CLIPDIR VREF [ASAN]   VREF: the host reference tool built for ARCH. VDEC_SRC points the build at a scratch copy.
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
DH=$HERE/../../../../../src/desktop-integration/darlinghost
VDEC_SRC=${VDEC_SRC:-$DH/provider/vdec}
. "$HERE/../../../../../src/startup/mldr/macos/host/host_arch.sh"
ARCH=$1 CLIPS=$2 VREF=$3 SAN=${4:-}
fail() { echo "v2 e2e: $*" >&2; exit 1; }
run() { if [ "$ARCH" = "$HOST_ARCH" ]; then "$@"; else arch -"$ARCH" "$@"; fi; }
T=$(mktemp -d "${TMPDIR:-/tmp}/v2e2e.XXXXXX")
trap 'rm -rf "$T"' EXIT
f=(-arch "$ARCH" -fobjc-arc -O1 -g -Wall -Wextra -Werror -Wno-deprecated-declarations -Wno-unused-parameter -I"$DH/include" -I"$DH/provider"
    -I"$DH/client" -I"$HERE" -I"$VDEC_SRC" -DVDEC_E2E)
[ -z "$SAN" ] || f+=(-fsanitize=address)
clang "${f[@]}" -DDH_KIND_VDEC -c "$DH/provider/dh_channel.c" -o "$T/chan.o"
clang "${f[@]}" "$HERE/vdec_core_test.m" "$T/chan.o" "$DH/client/dh_client_region.c" "$VDEC_SRC"/vdec_{ctl,engine,deliver,fmt}.m \
    "$VDEC_SRC"/vdec_{avcc,rings}.c -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework VideoToolbox \
    -framework Foundation -o "$T/e2e"
for fmt in 420v BGRA; do
	for group in "a a a" "a c a"; do
		args=()
		for c in $group; do
			[ -s "$T/$c.$fmt.ref" ] || run "$VREF" reader "$fmt" "$CLIPS/$c.mov" | cut -d' ' -f2- >"$T/$c.$fmt.ref"
			args+=("$CLIPS/$c.mov" "$T/$c.$fmt.ref")
		done
		run "$T/e2e" "$fmt" "${args[@]}" || fail "$ARCH $fmt $group: failed"
	done
done
echo "v2 e2e $ARCH OK"
