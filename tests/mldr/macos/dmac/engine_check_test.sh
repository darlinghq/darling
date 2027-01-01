#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Test of engine_check.sh with stub engines and a scratch git repository (no engine is built): the record keeps one line per
# engine, the check passes when the engine sources are the same at HEAD as at the recorded commit (changes to macos/dmac and to
# .md files included), fails when they differ unless ENGINES_STALE_OK=1, and only warns for an unrecorded engine. Env: OUT.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
R="${OUT:-$HERE/../../../../build-macos/dmac/engine_check_test}"
[ ! -e "$R" ] || chmod -R u+rwx "$R"; rm -rf "$R"; mkdir -p "$R" && R="$(cd "$R" && pwd -P)" || exit 2
REPO="$R/repo"; ENGINES="$R/eng"; bad=0
. "$HERE/engine_check.sh"
g() { git -C "$REPO" -c user.name=t -c user.email=t@example.invalid "$@"; }
mkdir -p "$REPO/src/startup/mldr/macos/dmac" "$REPO/src/startup/mldr/emu" "$REPO/tests/mldr/macos/ppcguest" "$ENGINES/fex" "$ENGINES/ppc/build"
git init -q "$REPO"; echo a > "$REPO/src/startup/mldr/loader.c"; echo a > "$REPO/src/startup/mldr/macos/dmac/d.c"; echo a > "$REPO/src/startup/mldr/macos/README.md"
H=tests/mldr/macos/ppcguest/ppcg_host.c; echo a > "$REPO/$H"
g add -A; g commit -q -m c1 2> /dev/null; C1="$(g rev-parse HEAD)"
echo stub1 > "$ENGINES/fex/fex_host"; echo stub2 > "$ENGINES/ppc/build/ppcg_host"
commit() { echo "$2" >> "$REPO/$1"; g commit -qam "$3" 2> /dev/null; }
# t NAME WANT_RC PATTERN: runs check_engines, expects the exit status and a line matching PATTERN
t() {
	local out rc; out="$(check_engines 2>&1)"; rc=$?
	if [ "$rc" = "$2" ] && echo "$out" | grep -Eq -- "$3"; then echo "ok: $1"; else echo "FAIL: $1 (rc $rc, want $2, pattern /$3/)"; echo "$out" | sed 's/^/  /'; bad=1; fi
}
t "no record: a warning, not a failure" 0 'fex_host sha256 [0-9a-f]{12} commit: not recorded'
t "an engine that is not built is named" 0 'engine dyld/out/test/launch: not built'
record_engines "$ENGINES" fex/fex_host
record_engines "$ENGINES" ppc/build/ppcg_host missing/file
[ "$(wc -l < "$ENGINES/engines-built.txt" | tr -d ' ')" = 2 ] && grep -q "^fex/fex_host	$C1	clean	" "$ENGINES/engines-built.txt" && echo "ok: the record keeps one line per engine, and skips a file that is not there" || { echo "FAIL: record"; cat "$ENGINES/engines-built.txt"; bad=1; }
t "same sources pass" 0 "fex_host sha256 [0-9a-f]{12} commit $C1"
commit src/startup/mldr/macos/dmac/d.c b "dmac only"; commit src/startup/mldr/macos/README.md b "docs only"
t "changes to macos/dmac and to .md files pass" 0 "commit $C1"
commit $H b "only ppcg_host.c"
t "a change of ppcg_host.c alone, which lies among the tests, fails" 1 'STALE engine ppc/build/ppcg_host: built from '"${C1:0:12}"
record_engines "$ENGINES" fex/fex_host ppc/build/ppcg_host; C1="$(g rev-parse HEAD)"
echo dirt >> "$REPO/$H"; record_engines "$ENGINES" ppc/build/ppcg_host; g checkout -q -- "$H"
t "local edits to ppcg_host.c are flagged" 0 'ppcg_host sha256 [0-9a-f]{12} commit [0-9a-f]{40} \(WARNING'
echo dirt >> "$REPO/src/startup/mldr/macos/dmac/d.c"; record_engines "$ENGINES" fex/fex_host ppc/build/ppcg_host; g checkout -q -- src
[ "$(grep -c '	clean	' "$ENGINES/engines-built.txt")" = 2 ] && echo "ok: local edits to dmac alone are not flagged" || { echo "FAIL: edits to dmac"; cat "$ENGINES/engines-built.txt"; bad=1; }
commit src/startup/mldr/loader.c b "loader"
t "changed engine sources fail" 1 'STALE engine fex/fex_host: built from '"${C1:0:12}"
ENGINES_STALE_OK=1 t "ENGINES_STALE_OK=1 lets them pass, and still says so" 0 'STALE engine fex/fex_host'
record_engines "$ENGINES" fex/fex_host ppc/build/ppcg_host
t "a rebuilt engine recorded at HEAD passes" 0 'fex_host sha256 [0-9a-f]{12} commit [0-9a-f]{40}'
sed -i '' "s/^\(ppc[^	]*	\)[0-9a-f]\{40\}/\1$C1/" "$ENGINES/engines-built.txt"
t "the other arch's record is still there, and stale" 1 'STALE engine ppc/build/ppcg_host'
echo stub3 > "$ENGINES/ppc/build/ppcg_host"
t "a binary that changed since its record is unrecorded, not stale" 0 'ppcg_host sha256 [0-9a-f]{12} commit: not recorded'
sed -i '' "s/^\(fex[^	]*	\)[0-9a-f]\{40\}/\10000000000000000000000000000000000000000/" "$ENGINES/engines-built.txt"
t "a recorded commit unknown here is printed and not checked" 0 'commit 0{40}$'
echo dirt >> "$REPO/src/startup/mldr/loader.c"; record_engines "$ENGINES" fex/fex_host
t "local edits at build time are flagged" 0 'commit [0-9a-f]{40} \(WARNING: built with local edits'
exit $bad
