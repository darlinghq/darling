#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Fetch pinned FreeBSD release/14.2.0 msun sources (BSD-2-Clause / SunPro permissive; zero Moshier/Cephes).
# Usage: fetch_msun.sh OUT_DIR STAMP (OUT_DIR must not exist).
set -euo pipefail
OUT="${1:?usage: fetch_msun.sh OUT_DIR STAMP}"
STAMP="${2:?usage: fetch_msun.sh OUT_DIR STAMP}"
PIN=c8918d6c7412fce87922e9bd7e4f5c7d7ca96eb7
[ ! -e "$OUT" ] && [ ! -e "$OUT.partial" ] || { echo "FAIL: $OUT or $OUT.partial exists; move it away" >&2; exit 1; }
P="$OUT.partial"
mkdir -p "$P"
git -C "$P" init -q
git -C "$P" remote add origin https://github.com/freebsd/freebsd-src.git
git -C "$P" sparse-checkout set --no-cone /COPYRIGHT /lib/msun/ld128 /lib/msun/src /lib/msun/Makefile
git -C "$P" fetch -q --depth 1 --filter=blob:none origin "$PIN"
git -C "$P" checkout -q --detach FETCH_HEAD
[ "$(git -C "$P" rev-parse HEAD)" = "$PIN" ] || { echo "FAIL: $P HEAD mismatch" >&2; exit 1; }
printf '%s\n' "$STAMP" >"$P/.fetched"
mv "$P" "$OUT"
