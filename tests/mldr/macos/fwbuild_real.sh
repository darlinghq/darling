#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# fwbuild's capture of Darling's real CMakeLists.txt files (CF, Foundation, AppKit, CoreGraphics, Onyx2D, ICU, at the plan's pins) must give
# the committed, ordered source lists (fwbuild/real/expected/, AppKit and ICU in two halves), twice the same. An upstream bump shows up as a reviewable diff of those files.
# The sources are private shallow clones under ORACLE_EXT (never a shared dir). Env: OUT (build-macos/tests). Prints "fwbuild_real OK".
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}"
X="${ORACLE_EXT:-$OUT/fwbuild-real-ext}"
FX="$HERE/fwbuild/real"
export PYTHONDONTWRITEBYTECODE=1
mkdir -p "$OUT"
command -v cmake > /dev/null || { echo "FAIL: cmake is not installed; the source lists are read by running the CMakeLists.txt files"; exit 1; }
fetch_at() { # name repo sha: the CMake files only, so the clone is small
	local d="$X/$1" g
	[ -d "$d/.git" ] && [ "$(git -C "$d" rev-parse HEAD)" = "$3" ] && return
	[ ! -e "$d" ] || { echo "FAIL: $d exists but is not at $3"; exit 1; }
	rm -rf "$d.partial"; mkdir -p "$d.partial"
	g=(git -C "$d.partial" -c filter.lfs.smudge= -c filter.lfs.process= -c filter.lfs.required=false)
	git -C "$d.partial" init -q; git -C "$d.partial" remote add origin "https://github.com/darlinghq/$2.git"
	git -C "$d.partial" sparse-checkout set --no-cone 'CMakeLists.txt' '*.cmake'
	"${g[@]}" fetch -q --depth 1 --filter=blob:none origin "$3"; "${g[@]}" checkout -q --detach FETCH_HEAD
	[ "$(git -C "$d.partial" rev-parse HEAD)" = "$3" ] || { echo "FAIL: $1 is not at $3"; exit 1; }
	mv "$d.partial" "$d"
}
have="$(cmake --version | awk 'NR==1{print $3}')"
if [ "$have" != "$(cat "$FX/expected/CMAKE_VERSION")" ]; then
	echo "WARNING: these lists were made with cmake $(cat "$FX/expected/CMAKE_VERSION"), this is $have: a difference below may be CMake's, not the library's"
fi
mkdir -p "$X"
fetch_at cocotron darling-cocotron 8e5d33448246082ee1f496d684a9ddd943375976
fetch_at corefoundation darling-corefoundation 7e50360da60a4226e888947cb506a4b063a767fd
fetch_at foundation darling-foundation 9259398c5c5686eb9ff90421787283452c398bca
fetch_at icu darling-icu 89b3618a521950763c46a3cea07c4e36e0cb3baf
expected() { # name parts: the committed list, in order, from NAME.txt or NAME.1.txt .. NAME.<parts>.txt; a missing or extra part fails
	local n="$1" k="$2" i f
	if [ "$k" = 1 ]; then cat "$FX/expected/$n.txt"; else
		for i in $(seq 1 "$k"); do f="$FX/expected/$n.$i.txt"; [ -f "$f" ] || { echo "FAIL: $f is missing" >&2; return 1; }; cat "$f"; done
	fi
	[ "$(ls "$FX/expected" | grep -c "^$n\.")" = "$([ "$k" = 1 ] && echo 1 || echo "$k")" ] || { echo "FAIL: fwbuild/real/expected has other files for $n than the $k expected" >&2; return 1; }
}
check() { # name dir parts
	local got="$OUT/fwbuild-real-$1.txt"
	python3 -I "$HERE/../../../src/startup/mldr/macos/fwbuild/capture.py" "$2" "$FX/$1.cfg" "$OUT/fwbuild-real-work" "$REPO/cmake" "$OUT/fwbuild-real-$1.pins" > "$got"
	expected "$1" "$3" > "$got.expected" || exit 1
	diff -u "$got.expected" "$got" > "$got.diff" || { head -20 "$got.diff"; echo "FAIL: $1 differs from fwbuild/real/expected/$1*.txt"; exit 1; }
	python3 -I "$HERE/../../../src/startup/mldr/macos/fwbuild/capture.py" "$2" "$FX/$1.cfg" "$OUT/fwbuild-real-work" "$REPO/cmake" | cmp -s - "$got" || { echo "FAIL: $1 is not the same twice"; exit 1; }
	echo "$1: $(wc -l < "$got" | tr -d ' ') sources, equal to the committed list and the same twice"
}
rm -f "$OUT"/fwbuild-real-*.pins
check corefoundation "$X/corefoundation" 1
check foundation "$X/foundation" 1
check appkit "$X/cocotron/AppKit" 2
check coregraphics "$X/cocotron/CoreGraphics" 1
check onyx2d "$X/cocotron/Onyx2D" 1
check icu "$X/icu/darling" 2
# the six libraries together must hit exactly the warnings module_warnings.txt pins: a pin that no longer fires is stale
cat "$OUT"/fwbuild-real-*.pins | LC_ALL=C sort -u > "$OUT/fwbuild-real-pins-hit.txt"
grep -v '^#' "$HERE/../../../src/startup/mldr/macos/fwbuild/module_warnings.txt" | grep . | awk '{print $1, $2}' | LC_ALL=C sort -u > "$OUT/fwbuild-real-pins.txt"
diff -u "$OUT/fwbuild-real-pins.txt" "$OUT/fwbuild-real-pins-hit.txt" || { echo "FAIL: module_warnings.txt (-) and the warnings the six libraries hit (+) differ"; exit 1; }
echo "ok: the six libraries hit all $(wc -l < "$OUT/fwbuild-real-pins.txt" | tr -d ' ') pinned module warnings and no other"
echo "fwbuild_real OK"
