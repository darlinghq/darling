#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds and runs the dmac slice classifier test (headless, no engine). Env: DMAC_SRC (source dir, for scratch copies), OUT.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
SRC="${DMAC_SRC:-$REPO/src/startup/mldr/macos/dmac}"
OUT="${OUT:-$REPO/build-macos/dmac}"
. "$REPO/src/startup/mldr/macos/host/host_arch.sh"
mkdir -p "$OUT"
clang -arch "$HOST_ARCH" -std=c11 -Wall -Wextra -Werror -I"$SRC" -I"$REPO/src/startup/mldr" "$SRC/dmac_pick.c" "$REPO/src/startup/mldr/fat_slice.c" "$HERE/pick_test.c" -o "$OUT/pick_test"
rc=0; "$OUT/pick_test" > "$OUT/pick.log" || rc=$?
grep -v '^ok:' "$OUT/pick.log" || true
n="$(grep -c '^ok:' "$OUT/pick.log" || true)"
[ "$rc" = 0 ] && [ "$n" -gt 0 ] && ! grep -q '^FAIL' "$OUT/pick.log" || { echo "FAIL: pick_test status $rc, $n rows passed"; exit 1; }
echo "pick_test: $n rows passed"
