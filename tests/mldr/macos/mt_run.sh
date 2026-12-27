#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Thread tests of FEXCore as fex_host uses it. Env: OUT, FEX_OUT; MT_SRC, MT_BUILD_ONLY, MT_NO_BUILD, MT_ONLY for mt_probes.py.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/mt}"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
. "$REPO/src/startup/mldr/macos/host/host_arch.sh"
require_host_arch arm64 "FEX is arm64-host only"
mkdir -p "$OUT/fexmt"

build() {
# run.sh links any harness source against FEXCore with the flags FEXCore was built with
env BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$OUT/fexmt" FEX_HOST_SRC="${MT_SRC:-$FEX_DIR/fex_mt_test.cpp}" \
	JOBS="${JOBS:-4}" "$FEX_DIR/run.sh" >"$OUT/fexmt/build.log" 2>&1 || { tail -30 "$OUT/fexmt/build.log"; exit 1; }
mv "$OUT/fexmt/fex_host" "$OUT/fexmt/fex_mt_test"

}
[ -n "${MT_NO_BUILD:-}" ] || build
[ -z "${MT_BUILD_ONLY:-}" ] || exit 0

fail=0
want() { [ -z "${MT_ONLY:-}" ] || [[ "|$MT_ONLY|" == *"|$1|"* ]]; }
for c in churn inval "chg direct" "chg indirect" "split 0" "split 14" "split 62"; do
	want "$c" || continue
	rc=0; perl -e 'alarm 50; exec @ARGV' "$OUT/fexmt/fex_mt_test" $c >"$OUT/fexmt/case.log" 2>&1 || rc=$?
	if [ "$rc" = 0 ]; then echo "  ok: $c"; else echo "FAIL: $c: rc=$rc $(tail -3 "$OUT/fexmt/case.log")"; fail=1; fi
done
[ "$fail" = 0 ] || exit 1
echo "mt OK"
