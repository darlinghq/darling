#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# region_check.sh with a stand-in lldb: what counts, what is skipped, what fails; and two planted defects.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
D="$(mktemp -d "${TMPDIR:-/tmp}/regchk.XXXXXX")"
trap 'rm -rf "$D"' EXIT
mkdir "$D/bin"
cat > "$D/bin/lldb" <<'STAND_IN'
#!/bin/bash
listing='[0x0000000100000000-0x0000000100004000) r-x'
refused='error: attach failed: attach failed (Not allowed to attach to process.  Look in the console messages)'
case "$CASE" in
listing) echo "$listing" ;;
refused) echo "$refused" >&2; exit 1 ;;
gone) echo 'error: attach failed: no such process' >&2; exit 1 ;;
limit) exec sleep 20 ;;
partial) echo "$listing"; exec sleep 20 ;;
empty) ;;
esac
STAND_IN
chmod +x "$D/bin/lldb"

row() { # SCRIPT CASE: the exit status and the lines a suite would print
	local rc=0
	CASE="$2" PATH="$D/bin:$PATH" REGION_LIMIT=2 bash -c 'set -euo pipefail; . "$1"; region_lldb 1 "$2" || exit 4; region_end suite' \
		_ "$1" "$D" > "$D/row.out" 2>&1 || rc=$?
	echo "rc=$rc $(grep -E 'SKIPPED|FAIL|^suite' "$D/row.out" | tr '\n' '|')"
}

check() { # SCRIPT: 0 when every case ends as it must
	local bad=0 got c
	got="$(row "$1" listing)"; [ "$got" = "rc=0 suite OK|" ] || { echo "case listing: $got"; bad=1; }
	got="$(row "$1" refused)"
	case "$got" in "rc=0   SKIPPED: "*"Not allowed to attach to process"*"|suite OK except the skipped region check|") ;; *) echo "case refused: $got"; bad=1 ;; esac
	for c in gone empty; do
		got="$(row "$1" $c)"
		case "$got" in "rc=4 FAIL: region check: no region listing"*) ;; *) echo "case $c: $got"; bad=1 ;; esac
	done
	for c in limit partial; do
		got="$(row "$1" $c)"
		case "$got" in "rc=4 FAIL: region check: lldb did not finish"*) ;; *) echo "case $c: $got"; bad=1 ;; esac
	done
	return $bad
}

check "$HERE/region_check.sh" || { echo "FAIL: region_check.sh"; exit 1; }
echo "  ok: listing counts; not permitted is skipped by name; guest gone, empty output and the time limit fail"
planted() { # NAME SED_EXPR
	sed -e "$2" "$HERE/region_check.sh" > "$D/mutant.sh"
	! cmp -s "$HERE/region_check.sh" "$D/mutant.sh" || { echo "FAIL: mutant '$1' changed nothing"; exit 1; }
	! check "$D/mutant.sh" > "$D/mutant.out" || { echo "FAIL: mutant '$1' was not caught"; exit 1; }
	echo "  caught: $1 ($(head -n 1 "$D/mutant.out" | cut -c1-90))"
}
planted "every failure counts as skipped" 's/if \[ -n "\$denied" \]; then/if true; then/'
planted "a skip is printed as OK" 's/OK except the skipped region check/OK/'
echo "region_check OK"
