#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The exit codes the README documents for dmac are exactly the ones argv_test.sh asserts, and the paths it names exist.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
R="${README:-$REPO/src/startup/mldr/macos/README.md}"
sec="$(sed -n '/^## dmac: one front end/,/^## Known limitations/p' "$R")"
doc="$(echo "$sec" | grep -oE '(^|[ ,(])(6[4-9]|71) (usage|unrunnable|malformed|engine|PROG|`execv`|bundle)' | grep -oE '6[4-9]|71' | sort -u | tr '\n' ' ')"
tst="$({ grep -oE 'neg "[^"]*" 6[4-9] ' "$HERE/argv_test.sh" | grep -oE ' 6[4-9] '; grep -oE '\[ "\$rc" = 71 \]' "$HERE/bundle.sh" | grep -oE '71'; } | tr -d ' ' | sort -u | tr '\n' ' ')"
[ "$doc" = "$tst" ] || { echo "FAIL: README exit codes ($doc) differ from the ones argv_test.sh asserts ($tst)"; exit 1; }
for p in dmac/build.sh tests/mldr/macos/dmac/pick.sh tests/mldr/macos/dmac/argv_test.sh tests/mldr/macos/dmac/run.sh tests/mldr/macos/dmac/libsys.sh tests/mldr/macos/dmac/multidylib.sh tests/mldr/macos/dmac/bundle.sh tests/mldr/macos/dmac/bplist_unit.sh tests/mldr/macos/dmac/corpora.sh tests/mldr/macos/dmac/diff_test.sh tests/mldr/macos/dmac/diff.sh tests/mldr/macos/dmac/ci.sh tests/mldr/macos/dmac/inputs.sh; do
	[ -e "$REPO/src/startup/mldr/macos/$p" ] || [ -e "$REPO/$p" ] || { echo "FAIL: $p is named but missing"; exit 1; }
done
echo "ok: README exit codes ($doc) match argv_test.sh, named files exist"
