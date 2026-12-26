#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds and runs the dmac slice classifier test (headless, no engine). Env: DMAC_SRC (source dir, for scratch copies), OUT.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
SRC="${DMAC_SRC:-$REPO/src/startup/mldr/macos/dmac}"
OUT="${OUT:-$REPO/build-macos/dmac}"
mkdir -p "$OUT"
clang -std=c11 -Wall -Wextra -Werror -I"$SRC" -I"$REPO/src/startup/mldr" "$SRC/dmac_pick.c" "$REPO/src/startup/mldr/fat_slice.c" "$HERE/pick_test.c" -o "$OUT/pick_test"
"$OUT/pick_test" | tee "$OUT/pick.log" | grep -v '^ok:' || true
! grep -q '^FAIL' "$OUT/pick.log" && echo "pick_test: $(grep -c '^ok:' "$OUT/pick.log") rows passed"
