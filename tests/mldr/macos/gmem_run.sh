#!/bin/bash
# Build and run the guest-memory-layer tests (mldr/gmem.c). GMEM_DIR overrides the mldr source dir
# (mutation probes use a scratch copy). Output goes to $OUT (default build-macos/tests).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}/gmem"
SRC="${GMEM_DIR:-$REPO/src/startup/mldr/macos}"
mkdir -p "$OUT"
. "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
require_host_arch arm64 "arm64-native guests run in-process (co-residence path)"
clang -arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-builtin -fno-stack-protector -ffreestanding -nostdlib -I"$SRC" -c "$SRC/gmem.c" -o "$OUT/gmem.o"
UND="$(nm -u "$OUT/gmem.o")"
[ -z "$UND" ] || { echo "FAIL: gmem.o has undefined symbols: $UND"; exit 1; }
clang -arch "$HOST_ARCH" -O2 -Wall -Wextra -I"$SRC" "$HERE/gmem_test.c" "$OUT/gmem.o" -o "$OUT/gmem_test"
GMEM_OPS="${GMEM_OPS:-20000}" "$OUT/gmem_test" "$OUT"
# what gmem returns when the host fails it: a copy of gmem.c whose host calls can be made to
sed 's|^#include "sys_host.h"$|&\n#include "gmem_inject.h"|' "$SRC/gmem.c" >"$OUT/gmem_inj.c"
! cmp -s "$OUT/gmem_inj.c" "$SRC/gmem.c" || { echo "FAIL: the host failure hook did not apply"; exit 1; }
clang -arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-builtin -fno-stack-protector -ffreestanding -nostdlib -I"$SRC" -I"$HERE" -c "$OUT/gmem_inj.c" -o "$OUT/gmem_inj.o"
clang -arch "$HOST_ARCH" -O2 -Wall -Wextra -DGMEM_INJECT -I"$SRC" "$HERE/gmem_test.c" "$OUT/gmem_inj.o" -o "$OUT/gmem_test_inj"
"$OUT/gmem_test_inj" "$OUT"
