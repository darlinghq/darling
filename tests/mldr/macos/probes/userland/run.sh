#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Runs the objc4 / CoreFoundation / libdispatch build-gap probe at -O2 with zero .sdk/ headers and no APSL linking.
# Env: EXT (build-macos/userland-probe/ext), OUT (build-macos/userland-probe/out), CXX_OUT (build-macos/cxx/out), CXX_EXT, SKIP_FETCH=1.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
EXT="${EXT:-$REPO/build-macos/userland-probe/ext}"
OUT="${OUT:-$REPO/build-macos/userland-probe/out}"
CXX_OUT="${CXX_OUT:-$REPO/build-macos/cxx/out}"
CXX_EXT="${CXX_EXT:-$REPO/build-macos/dyld/ext}"
export CXX_EXT

if [ "${SKIP_FETCH:-0}" != 1 ]; then
	"$HERE/fetch.sh" "$EXT"
fi
if [ ! -f "$CXX_OUT/libc++.1.dylib" ] || [ ! -f "$CXX_OUT/libc++abi.dylib" ]; then
	EXT="$CXX_EXT" OUT="$CXX_OUT" SKIP_FETCH="${SKIP_FETCH:-0}" "$REPO/src/startup/mldr/macos/libcxx/build.sh"
fi

python3 -I "$HERE/probe.py" --self-test
python3 -I "$HERE/probe.py" --repo "$REPO" --ext "$EXT" --cxx-out "$CXX_OUT" --out "$OUT"
python3 -I -c "import json,sys; d=json.load(open(sys.argv[1])); libs=d['libraries']; assert len(libs)==3; assert all(l['total_sources']>0 and not l['sdk_leaks'] for l in libs)" "$OUT/report.json"
echo "userland_probe OK"
