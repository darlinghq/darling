#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The red side of the proof: each planted/*.patch is a defect in the model of the bridge (proof_bridge.c): a result not written back,
# an argument swapped, a wrong byte order. For each one the file is patched, mldr_proof_native is built and run under a time limit,
# and the file is put back. It must not pass, and the way it ended is named: a check (FAIL lines, status 1), the time limit (124), a
# crash (128 + signal). Usage: planted.sh BUILD_DIR   (a build directory of the emu/m68k project with the target mldr_proof_native)
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../../.." && pwd)
B=${1:?usage: planted.sh BUILD_DIR}
F=$HERE/proof_bridge.c
SAVE=$(mktemp)
cp "$F" "$SAVE"
# the build directory is left with the unplanted proof, not the last planted one
trap 'cp "$SAVE" "$F"; rm -f "$SAVE"; cmake --build "$B" --target mldr_proof_native > /dev/null 2>&1' EXIT
bad=0
run() { cmake --build "$B" --target mldr_proof_native > "$B/planted_build.log" 2>&1 || return 99
	"$ROOT/tests/mldr/with_limit.sh" 60 "$B/mldr_proof_native" > "$B/planted_run.log" 2>&1; }
run; rc=$?
[ $rc -eq 0 ] || { echo "FAIL: the unplanted proof does not pass (status $rc)"; exit 1; }
echo "unplanted: PASS"
for p in "$HERE"/planted/*.patch; do
	name=$(basename "$p" .patch)
	cp "$SAVE" "$F"
	(cd "$HERE" && patch -s -p1 < "$p") || { echo "FAIL: $name does not apply"; bad=1; continue; }
	run; rc=$?
	cp "$SAVE" "$F"
	case $rc in
	0) echo "SURVIVED: $name (the proof passed)"; bad=1 ;;
	99) echo "FAIL: $name does not build"; bad=1 ;;
	124) echo "ended by the time limit: $name" ;;
	1) echo "caught by a check: $name ($(grep -c '^FAIL' "$B/planted_run.log") FAIL lines)" ;;
	*) echo "ended by a crash: $name (status $rc)" ;;
	esac
done
[ $bad -eq 0 ] && echo "PASS planted" || exit 1
