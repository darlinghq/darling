#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds the dmac front end into $OUT/dmac (default build-macos/dmac). Clean-room: no <mach-o/*.h> may be included.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dmac}"
SRC="${DMAC_SRC:-$HERE}"
. "$REPO/src/startup/mldr/macos/host/host_arch.sh"
if grep -n '#[[:space:]]*include[[:space:]]*<mach-o/' "$SRC"/*.[ch]; then echo "FAIL: <mach-o/*.h> is not allowed in dmac"; exit 1; fi
mkdir -p "$OUT"
clang -arch "$HOST_ARCH" -std=gnu11 -Wall -Wextra -Werror -O2 -I"$SRC" -I"$REPO/src/startup/mldr" -DDMAC_DEFAULT_ENGINES="\"${DMAC_ENGINES_DEFAULT:-$REPO/build-macos}\"" \
	"$SRC/dmac.c" "$SRC/dmac_pick.c" "$SRC/dmac_bundle.c" "$REPO/src/startup/mldr/fat_slice.c" "$REPO/src/startup/mldr/macos/launcher/prefix_account.c" -o "$OUT/dmac"
echo "$OUT/dmac"
