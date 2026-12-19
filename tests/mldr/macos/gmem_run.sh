#!/bin/bash
# Build and run the guest-memory-layer tests (mldr/gmem.c). GMEM_DIR overrides the mldr source dir
# (mutation probes use a scratch copy). Output goes to $OUT (default build-macos/tests).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
[ ! -x "$REPO/tests/mldr/macos/check_licence_hygiene.sh" ] || "$REPO/tests/mldr/macos/check_licence_hygiene.sh" --staged --repo "$REPO"
OUT="${OUT:-$REPO/build-macos/tests}/gmem"
SRC="${GMEM_DIR:-$REPO/src/startup/mldr/macos}"
mkdir -p "$OUT"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
clang -arch arm64 -O2 -Wall -Wextra -Werror -fno-builtin -fno-stack-protector -ffreestanding -nostdlib -I"$SRC" -c "$SRC/gmem.c" -o "$OUT/gmem.o"
UND="$(nm -u "$OUT/gmem.o")"
[ -z "$UND" ] || { echo "FAIL: gmem.o has undefined symbols: $UND"; exit 1; }
clang -arch arm64 -O2 -Wall -Wextra -I"$SRC" "$HERE/gmem_test.c" "$OUT/gmem.o" -o "$OUT/gmem_test"
GMEM_OPS="${GMEM_OPS:-20000}" "$OUT/gmem_test" "$OUT"
