# SPDX-License-Identifier: GPL-3.0-only
# Differential harness for dmac, sourced by the case lists (libsys.sh, multidylib.sh, corpora.sh). One case runs a guest through
# `dmac run`, the same guest straight through its engine (optional) and a host build of the same source (or a
# literal stdout), each in a fresh copy of the fixture as its cwd, and compares exit status, stdout and the file
# tree the run leaves behind (difftree.py: modes, contents, links, hardlinks, extended attributes, flags, set times). The reference must be built for the host CPU; this file never picks one.
#
# Before each `dcase NAME GUEST [ARG...]` set (all are reset after the case):
#   D_STATUS   required exit status of every run
#   D_REF      host reference program, or D_LITERAL: the exact stdout (no reference run)
#   D_OPTS     array, dmac options (--libsystem L, --root R); D_DIRECT: array, engine command prefix for the direct run
#   D_ENV      array of NAME=VALUE for `env -i` (default PATH=/usr/bin:/bin LC_ALL=C TZ=UTC)
#   D_FIXTURE  directory copied as each run's cwd (default empty); D_STDIN file (default /dev/null)
#   D_MUST     ERE the stdout must match; D_STDERR=all compares whole stderr, otherwise the engine banner (direct vs dmac)
# In ARGs, @W@ becomes the work dir (recreated for each run at the same path). Stdout with a FAIL line fails the case. Status >= 128, or 70 with an
# engine `fex_host:`/`ppcg_host:` line on stderr, is reported as an engine fault, not as a diff.
# D_ONLY=NAME in the environment runs that case alone (probes.py); a run in which it does not come up fails.
# Needs DMAC, ENGINES (`dmac run --engines`) and D_OUT set by the caller. `dsummary` prints the totals and returns 1 on
# any failure or on a skipped arch named in REQUIRE.
D_HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$D_HERE/wipe.sh"
shopt -u patsub_replacement 2> /dev/null || true # bash >= 5.2 would expand & in the @W@ replacement (applies to the sourcing shell)
# engine lines on stderr; fex_host and ppcg_host refuse a guest exit status of 70 and keep it for their own faults, so
# status 70 with any engine line besides the banner is a fault (a guest without an engine may exit 70 itself)
D_ENGINE_MSG='^(fex_host|ppcg_host): '
D_OK=0; D_BAD=0; D_FAULTS=0; D_SKIPPED=()
dreset() { D_STATUS=""; D_REF=""; D_LITERAL=""; D_MUST=""; D_STDERR=""; D_FIXTURE=""; D_STDIN=/dev/null
	D_OPTS=(); D_DIRECT=(); D_ENV=(PATH=/usr/bin:/bin LC_ALL=C TZ=UTC); D_HAVE_LITERAL=0; }
dreset
dliteral() { D_LITERAL="$1"; D_HAVE_LITERAL=1; }
dskip() { echo "SKIP $1: $2"; D_SKIPPED+=("$1"); }
d_banner() { grep -E "${D_ENGINE_MSG}host arch=" "$1" | head -1; }
d_engine_msg() { grep -E "$D_ENGINE_MSG" "$1" | grep -v ': host arch=' | grep -v 'translated_blocks=' | tail -1; }

# d_run TAG CMD...: one run in a fresh work dir, at the same path for every run so arguments naming it are equal;
# leaves $D_OUT/TAG.{out,err,rc,tree}; returns 1 when the work dir or its listing could not be made
d_run() {
	local tag="$1"; shift
	local w="$D_OUT/work" a=() x
	# a guest may leave dirs without permissions, or files that are immutable or append-only (uchg, uappnd, which difftree.py
	# compares); wipe_dir gives them back, inside $w only, so nothing of the last run stays
	wipe_dir "$w" || { echo "cannot remove the last run's $w (wipe_dir refused or failed)" > "$D_OUT/$tag.setup"; return 1; }
	[ ! -e "$w" ] || { echo "cannot remove the last run's $w" > "$D_OUT/$tag.setup"; return 1; }
	if [ -n "$D_FIXTURE" ]; then [ -d "$D_FIXTURE" ] && cp -pR "$D_FIXTURE" "$w"; else mkdir -p "$w"; fi || { echo "cannot set up $w from '${D_FIXTURE}'" > "$D_OUT/$tag.setup"; return 1; }
	w="$(cd "$w" && pwd -P)" && [ -n "$w" ] || { echo "cannot enter the work dir" > "$D_OUT/$tag.setup"; return 1; }
	# every entry of the copy gets its own fixed old time: a time a guest copies from one entry to another is then the same value in
	# every run, whatever the time since the fixture was made
	python3 -I -B "$D_HERE/difftree.py" --age "$w" 2> "$D_OUT/$tag.setup" || { echo "difftree.py --age failed: $(tail -1 "$D_OUT/$tag.setup")" > "$D_OUT/$tag.setup"; return 1; }
	for x in "$@"; do a+=("${x//@W@/$w}"); done
	# the fixture's times, and the time now, so difftree.py can tell a modification time the run set from one it got by writing
	python3 -I -B "$D_HERE/difftree.py" --snapshot "$w" > "$D_OUT/$tag.snap" 2> "$D_OUT/$tag.setup" || { echo "difftree.py failed: $(tail -1 "$D_OUT/$tag.setup")" > "$D_OUT/$tag.setup"; return 1; }
	(cd "$w" && umask 022 && perl -e 'alarm 60; exec @ARGV' -- env -i "${D_ENV[@]}" "${a[@]}" < "$D_STDIN" > "$D_OUT/$tag.out" 2> "$D_OUT/$tag.err") 2> /dev/null # bash's own "Segmentation fault" notice
	echo $? > "$D_OUT/$tag.rc"
	python3 -I -B "$D_HERE/difftree.py" "$w" "$D_OUT/$tag.snap" > "$D_OUT/$tag.tree" 2> "$D_OUT/$tag.setup" || { echo "difftree.py failed: $(tail -1 "$D_OUT/$tag.setup")" > "$D_OUT/$tag.setup"; return 1; }
	rm -f "$D_OUT/$tag.setup"
}
d_fault() { # TAG: engine fault?
	local rc; rc="$(cat "$D_OUT/$1.rc")"
	[ "$rc" -ge 128 ] || { [ "$rc" = 70 ] && [ -n "$(d_engine_msg "$D_OUT/$1.err")" ]; }
}

dcase() {
	local name="$1" guest="$2"; shift 2
	[ "${D_ONLY:-$name}" = "$name" ] || { dreset; return; }
	local t="$D_OUT/$name" runs=(m) why="" r
	[ -n "$D_STATUS" ] || { echo "FAIL: $name: D_STATUS not set"; D_BAD=$((D_BAD + 1)); dreset; return; }
	mkdir -p "$(dirname "$t")"; rm -f "$t".*.setup
	if [ "$D_HAVE_LITERAL" = 0 ] && [ -z "$D_REF" ]; then echo "FAIL: $name: neither D_REF nor D_LITERAL"; D_BAD=$((D_BAD + 1)); dreset; return; fi
	d_run "$name.m" "$DMAC" run --engines "$ENGINES" ${D_OPTS[@]+"${D_OPTS[@]}"} "$guest" "$@" &&
	if [ "${#D_DIRECT[@]}" -gt 0 ]; then runs+=(d); d_run "$name.d" "${D_DIRECT[@]}" "$guest" "$@"; fi &&
	if [ "$D_HAVE_LITERAL" = 1 ]; then printf '%s\n' "$D_LITERAL" > "$t.lit"; else runs+=(r); d_run "$name.r" "$D_REF" "$@"; fi ||
		{ echo "FAIL: $name: $(cat "$t".*.setup 2> /dev/null | head -1)"; D_BAD=$((D_BAD + 1)); dreset; return; }

	for r in m d; do case " ${runs[*]} " in *" $r "*) [ -n "$why" ] || ! d_fault "$name.$r" || why="engine fault: $r status $(cat "$t.$r.rc") $(d_engine_msg "$t.$r.err")";; esac; done
	if [ -n "$why" ]; then echo "FAIL: $name: $why"; D_BAD=$((D_BAD + 1)); D_FAULTS=$((D_FAULTS + 1)); dreset; return; fi
	for r in "${runs[@]}"; do [ -n "$why" ] || [ "$(cat "$t.$r.rc")" = "$D_STATUS" ] || why="want status $D_STATUS, $r exited $(cat "$t.$r.rc")"; done
	local base=r; [ "$D_HAVE_LITERAL" = 1 ] && base=m
	[ -n "$why" ] || [ "$D_HAVE_LITERAL" = 0 ] || cmp -s "$t.lit" "$t.m.out" || why="stdout is not the expected text: $(head -c 80 "$t.m.out")"
	for r in "${runs[@]}"; do
		[ -n "$why" ] || cmp -s "$t.$base.out" "$t.$r.out" || why="stdout of $r differs from $base: $(diff "$t.$base.out" "$t.$r.out" | head -4 | tr '\n' ' ')"
		[ -n "$why" ] || cmp -s "$t.$base.tree" "$t.$r.tree" || why="files left by $r differ from $base: $(diff "$t.$base.tree" "$t.$r.tree" | head -4 | tr '\n' ' ')"
	done
	[ -n "$why" ] || [ -s "$t.m.out" ] || why="no stdout"
	[ -n "$why" ] || ! grep -q FAIL "$t.m.out" || why="the program reports failure: $(grep FAIL "$t.m.out" | head -2 | tr '\n' ' ')"
	[ -n "$why" ] || [ -z "$D_MUST" ] || grep -Eq "$D_MUST" "$t.m.out" || why="stdout lacks /$D_MUST/"
	if [ -z "$why" ] && [ "$D_STDERR" = all ]; then
		for r in "${runs[@]}"; do [ -n "$why" ] || cmp -s "$t.m.err" "$t.$r.err" || why="stderr of $r differs: $(diff "$t.m.err" "$t.$r.err" | head -4 | tr '\n' ' ')"; done
	elif [ -z "$why" ] && [ "${#D_DIRECT[@]}" -gt 0 ]; then
		[ -n "$(d_banner "$t.m.err")" ] && [ "$(d_banner "$t.m.err")" = "$(d_banner "$t.d.err")" ] || why="banner '$(d_banner "$t.d.err")' vs '$(d_banner "$t.m.err")'"
	fi
	if [ -z "$why" ]; then
		echo "ok: $name (${runs[*]}$([ "$D_HAVE_LITERAL" = 1 ] && echo ' + text'): status $D_STATUS, $(wc -l < "$t.m.out" | tr -d ' ') stdout lines, $(wc -l < "$t.m.tree" | tr -d ' ') files)"
		D_OK=$((D_OK + 1))
	else echo "FAIL: $name: $why"; tail -2 "$t.m.err"; D_BAD=$((D_BAD + 1)); fi
	dreset
}

dsummary() {
	local a req=0
	for a in ${D_SKIPPED[@]+"${D_SKIPPED[@]}"}; do case ",${REQUIRE:-}," in *",$a,"*) echo "FAIL: $a is required but its inputs are not built"; req=1;; esac; done
	[ -z "${D_ONLY:-}" ] || [ $((D_OK + D_BAD)) -gt 0 ] || { echo "FAIL: no case $D_ONLY was run"; req=1; }
	echo "diff: $D_OK ok, $D_BAD fail ($D_FAULTS engine fault), ${#D_SKIPPED[@]} skip${D_SKIPPED[*]:+ (${D_SKIPPED[*]})}${D_ONLY:+ (only $D_ONLY)}"
	[ "$D_BAD" = 0 ] && [ "$req" = 0 ]
}
