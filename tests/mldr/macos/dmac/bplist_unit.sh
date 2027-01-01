#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Runs every bplist_gen.py case through dmac_bplist_exec built with ASan and UBSan, each input in an exact-size heap buffer.
# Env: DMAC_SRC (source dir of dmac_bundle.c, default the tree's), OUT (scratch dir), PYPL (python with plistlib). Exit 0 only
# when the sanitized build ran and every case answered as its MANIFEST line says; a missing sanitizer runtime is a FAIL.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
SRC="${DMAC_SRC:-$REPO/src/startup/mldr/macos/dmac}"
OUT="${OUT:?OUT}/bplist_unit"; PYPL="${PYPL:-python3}"
CASES=53 # of bplist_gen.py; a fixed number, so that a case that gets lost fails here
. "$REPO/src/startup/mldr/macos/host/host_arch.sh"
rm -rf "$OUT"; mkdir -p "$OUT"
"$PYPL" -I "$HERE/bplist_gen.py" --all "$OUT/cases" || { echo "FAIL: bplist_unit: bplist_gen.py --all"; exit 1; }
if ! clang -arch "$HOST_ARCH" -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror \
	-I"$SRC" "$HERE/bplist_unit.c" "$SRC/dmac_bundle.c" -o "$OUT/unit" 2> "$OUT/build.err"; then
	echo "FAIL: bplist_unit: cannot build with -fsanitize=address,undefined (no sanitizer runtime?): $(head -3 "$OUT/build.err" | tr '\n' ' ')"; exit 1
fi
perl -e 'alarm 60; exec @ARGV' "$OUT/unit" "$OUT/cases" "$CASES" > "$OUT/run.out" 2>&1; rc=$?
if [ "$rc" != 0 ]; then echo "FAIL: bplist_unit rc=$rc: $(head -5 "$OUT/run.out" | tr '\n' ' ')"; exit 1; fi
echo "ok: bplist_unit (ASan, UBSan): $(cat "$OUT/run.out")"
