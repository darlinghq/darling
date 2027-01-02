#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The red side of the proof: each planted/*.patch is a defect in the model of the bridge (proof_bridge.c): a result not written back,
# an argument swapped, a wrong byte order. For each one the file is patched, mldr_proof_native is built and run under a time limit,
# and the file is put back. It must fail exactly the rows of NAME.rows (no more, no fewer; a row that did not run because its set-up failed is NOTRUN and is not a catch), and the way it ended is named: a check (status 1), the time limit (124), a
# crash (128 + signal). Usage: planted.sh BUILD_DIR   (a build directory of the emu/m68k project with the target mldr_proof_native)
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../../.." && pwd)
B=${1:?usage: planted.sh BUILD_DIR}
F=$HERE/proof_bridge.c
SAVE=$(mktemp)
cp "$F" "$SAVE"
# the build directory is left with the unplanted proof, not the last planted one
trap 'cp "$SAVE" "$F"; rm -f "$SAVE"; stale; cmake --build "$B" --target mldr_proof_native > /dev/null 2>&1' EXIT
bad=0
# proof_bridge.c is compiled anew every time: make goes by the time of a file, and an object built in the second of the last change would stay
stale() { find "$B" -type f -name 'proof_bridge.c.o' -exec rm -f {} +; }
run() { stale; cmake --build "$B" --target mldr_proof_native > "$B/planted_build.log" 2>&1 || return 99
	"$ROOT/tests/mldr/with_limit.sh" 60 "$B/mldr_proof_native" > "$B/planted_run.log" 2>&1; }
run; rc=$?
[ $rc -eq 0 ] || { echo "FAIL: the unplanted proof does not pass (status $rc)"; exit 1; }
BASE_SHA=$(shasum -a 256 "$B/mldr_proof_native" | cut -c1-64)
echo "unplanted: PASS (sha256 ${BASE_SHA:0:12})"
seen=""
for p in "$HERE"/planted/*.patch; do
	name=$(basename "$p" .patch)
	cp "$SAVE" "$F"
	(cd "$HERE" && patch -s -p1 --no-backup-if-mismatch < "$p") || { echo "FAIL: $name does not apply"; bad=1; continue; }
	touch "$F"
	run; rc=$?
	cp "$SAVE" "$F"; touch "$F"
	# the rows that must fail, one per line in NAME.rows (lines with # are comments); the run must fail exactly those rows
	want=$(grep -v '^#' "${p%.patch}.rows" | LC_ALL=C sort)
	got=$(grep '^FAIL ' "$B/planted_run.log" | sed 's/^FAIL //' | LC_ALL=C sort)
	# the binary of each defect differs from the unplanted one and from every other: one that does not is a script failure (not built, or a patch that changes nothing)
	sha=$(shasum -a 256 "$B/mldr_proof_native" | cut -c1-64)
	if [ "$rc" != 99 ] && [ "$sha" = "$BASE_SHA" ]; then echo "SCRIPT FAILURE: $name was not built, its binary equals the unplanted one (${sha:0:12})"; bad=1; continue; fi
	case " $seen " in *" $sha "*) echo "SCRIPT FAILURE: $name has the same binary as an earlier defect (${sha:0:12})"; bad=1; continue ;; esac
	seen="$seen $sha"
	case $rc in
	99) echo "FAIL: $name does not build"; bad=1; continue ;;
	0) echo "SURVIVED: $name (the proof passed)"; bad=1; continue ;;
	esac
	if grep -q '^NOTRUN ' "$B/planted_run.log"; then
		echo "NOT CAUGHT: $name (a set-up failed, which is not a catch): $(grep '^NOTRUN ' "$B/planted_run.log" | head -1)"; bad=1; continue
	fi
	how="caught by a check"; [ $rc -eq 124 ] && how="ended by the time limit"; [ $rc -gt 1 ] && [ $rc -ne 124 ] && how="ended by a crash (status $rc)"
	if [ "$got" = "$want" ]; then
		echo "$how: $name [binary ${sha:0:12}], by exactly its $(printf '%s\n' "$want" | wc -l | tr -d ' ') row(s): $(printf '%s' "$want" | head -1 | cut -c1-60)"
	else
		echo "WRONG ROWS: $name ($how) [binary ${sha:0:12}]"; echo "  wanted: $(printf '%s | ' $want | head -c 300)"; printf '%s\n' "$got" | sed 's/^/  got: /' | head -12; bad=1
	fi
done
[ $bad -eq 0 ] && echo "PASS planted" || exit 1
