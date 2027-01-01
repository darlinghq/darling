#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# One command for the dmac launch and differential tests, unattended: builds dmac, checks free disk, runs each test
# with a time bound, copies the output of a failing one under OUT/fail/, and exits 0 only if every step passed.
#   black: the launch path as a user sees it: guest output, status and files through `dmac run` (engines,
#          libSystem-linked and multi-dylib guests, bundles, corpora) and dmac's documented exit codes and refusals; the acceptance
#          tests a replacement implementation must pass.
#   white: tests of dmac's own implementation (slice classifier table, engine argv with stub engines, docs, harness
#          self-test, mutation probes), and on an arm64 host the first two again as an x86_64-host build under Rosetta 2
#          (a test of the host tool; no guest runs under Rosetta).
# Usage: ci.sh [--set black|white|all] [--out DIR]. Env: ENGINES, REQUIRE (passed on: a skipped required arch fails),
# MIN_FREE_GIB (default 10), DMAC_TEST_JOBS (caps the parallel mutant runs of probes.py, default 4, and of diff_test.sh,
# default the CPU count up to 8), and the input dirs libsys.sh, multidylib.sh and corpora.sh name. inputs.sh builds every
# input. DMAC_TEST_CASE, D_ONLY and PPC_CORES are unset: they would shrink a step to fewer cases. The first line names the
# commit tested, and says so when tracked files under src/startup/mldr or tests/mldr differ from it; then one line per engine
# and private libSystem the steps hand to a guest (path, first 12 digits of its SHA-256, or "missing": information only).
# ENGINES_STALE_OK=1 lets a run go on with engines built from other sources than HEAD (see engine_check.sh).
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
. "$REPO/src/startup/mldr/macos/host/host_arch.sh"
SET=all; CI_OUT="$REPO/build-macos/dmac-ci"
usage() { echo "usage: ci.sh [--set black|white|all] [--out DIR]"; exit 64; }
while [ $# -gt 0 ]; do
	case "$1" in --set|--out) [ $# -ge 2 ] || usage ;; esac
	case "$1" in
		--set) SET="${2:-}"; shift 2 ;;
		--out) CI_OUT="${2:-}"; shift 2 ;;
		*) usage ;;
	esac
done
case "$SET" in black|white|all) ;; *) echo "ci: --set must be black, white or all"; exit 64 ;; esac
[ -n "$CI_OUT" ] || { echo "ci: --out needs a directory"; exit 64; }

. "$HERE/engine_check.sh"
if COMMIT="$(git -C "$REPO" rev-parse --short=12 HEAD 2> /dev/null)"; then
	git -C "$REPO" diff --quiet HEAD -- src/startup/mldr tests/mldr 2> /dev/null || COMMIT="$COMMIT with local edits to tracked files under src/startup/mldr or tests/mldr"
else COMMIT="unknown (not a git checkout)"; fi
echo "ci: testing commit $COMMIT"
MIN="${MIN_FREE_GIB:-10}"; case "$MIN" in ''|*[!0-9]*) echo "ci: MIN_FREE_GIB must be a number of GiB"; exit 64 ;; esac
# --out is wiped on every run, so it must be new, empty, or an earlier ci.sh output (marker file)
. "$HERE/wipe.sh"
if ! wipe_guard "$CI_OUT" .dmac-ci; then
	echo "ci: $CI_OUT exists and is not a ci.sh output dir, or cannot be listed; refusing to wipe it"; exit 64
fi
wipe_dir "$CI_OUT" || exit 2; mkdir -p "$CI_OUT/fail" && CI_OUT="$(cd "$CI_OUT" && pwd -P)" || exit 2
: > "$CI_OUT/.dmac-ci"; echo "$COMMIT" > "$CI_OUT/commit.txt"
free="$(df -k "$CI_OUT" | awk 'NR == 2 { print int($4 / 1048576) }')"
[ "$free" -ge "$MIN" ] || { echo "ci: only $free GiB free where $CI_OUT is, below MIN_FREE_GIB=$MIN"; exit 2; }
ENGINES="${ENGINES:-$REPO/build-macos}"; . "$HERE/paths.sh"
[ "$SET" = white ] || print_inputs
[ "$SET" = white ] || check_engines || { echo "ci: the engines are not built from the sources of HEAD; nothing was run"; exit 1; }
DMAC="$(OUT="$CI_OUT/dmac" "$REPO/src/startup/mldr/macos/dmac/build.sh" 2> "$CI_OUT/build.log" | tail -1)"
[ -x "$DMAC" ] || { cat "$CI_OUT/build.log"; echo "ci: dmac build failed"; exit 1; }
export DMAC
unset D_ONLY DMAC_TEST_CASE PPC_CORES # each would shrink a step (one case, one ppc core) and the step would still pass

ok=0; bad=0
# step SET NAME SECONDS CMD...: runs one test with OUT=$CI_OUT/NAME, bounded; its log is $CI_OUT/NAME.log
step() {
	local set="$1" name="$2" secs="$3"; shift 3
	[ "$SET" = all ] || [ "$SET" = "$set" ] || return 0
	local t0=$SECONDS rc
	# the step runs in its own process group; on timeout or exit the whole group is killed, so nothing it started
	# keeps writing while its output is copied or the next step runs
	OUT="$CI_OUT/$name" perl -e '
		my $s = shift; my $p = fork; die "fork: $!" unless defined $p;
		if (!$p) { setpgrp(0, 0); exec @ARGV; exit 127 }
		$SIG{ALRM} = sub { kill "TERM", -$p; sleep 2; kill "KILL", -$p; waitpid($p, 0); exit 142 };
		$SIG{$_} = sub { kill "TERM", -$p; waitpid($p, 0); exit 130 } for qw(INT TERM);
		alarm $s; waitpid($p, 0); my $r = $?; alarm 0; kill "KILL", -$p;
		exit($r & 127 ? 128 + ($r & 127) : $r >> 8)' "$secs" "$@" > "$CI_OUT/$name.log" 2>&1; rc=$?
	if [ "$rc" = 0 ]; then echo "ci: ok   $set $name ($((SECONDS - t0)) s): $(tail -1 "$CI_OUT/$name.log")"; ok=$((ok + 1))
	else
		echo "ci: FAIL $set $name (status $rc$([ "$rc" = 142 ] && echo ", over $secs s"), $((SECONDS - t0)) s): $(grep -m1 -E '^(FAIL|PROBE SURVIVED)' "$CI_OUT/$name.log")"
		mkdir -p "$CI_OUT/fail/$name"; cp "$CI_OUT/$name.log" "$CI_OUT/fail/$name/"
		[ ! -d "$CI_OUT/$name" ] || cp -pR "$CI_OUT/$name" "$CI_OUT/fail/$name/out" 2> /dev/null
		bad=$((bad + 1))
	fi
}
# COUNTED LABEL CMD...: runs CMD, shows its output, and ends with the rows that passed and failed, so the step line of ci.sh carries them
COUNTED='out="$(mktemp)"; "$@" > "$out" 2>&1; rc=$?; cat "$out"; n=$(grep -c "^ok:" "$out"); echo "$0: $n rows ok, $(grep -c "^FAIL" "$out") FAIL"; rm -f "$out"; [ "$n" -gt 0 ] || { echo "$0: no row passed"; rc=1; }; exit $rc'
step white pick 120 bash "$HERE/pick.sh"
step white argv 120 bash -c "$COUNTED" argv bash "$HERE/argv_test.sh"
if [ "$HOST_ARCH" != x86_64 ]; then
	if arch -x86_64 /usr/bin/true 2> /dev/null; then
		# system tools only: a Homebrew bash is arm64 and would switch the scripts back to the arm64 host
		X86HOST=(env -u DMAC PATH=/usr/bin:/bin:/usr/sbin:/sbin arch -x86_64 /bin/bash -c
			'. "$0"; require_host_arch x86_64 "this step tests the x86_64-host dmac"; exec /bin/bash "$1"' "$REPO/src/startup/mldr/macos/host/host_arch.sh")
		step white x86host-pick 120 "${X86HOST[@]}" "$HERE/pick.sh"
		step white x86host-argv 120 bash -c "$COUNTED" x86host-argv "${X86HOST[@]}" "$HERE/argv_test.sh"
	elif [ "$SET" != black ]; then echo "ci: SKIP white x86host: Rosetta 2 is not installed"; fi
fi
step white engine-check 120 bash "$HERE/engine_check_test.sh"
step white docs 60 bash "$HERE/docs_check.sh"
step white diff-selftest 7200 bash "$HERE/diff_test.sh"
step black bundle-plist 300 env PART=plist bash "$HERE/bundle.sh"
step black run 300 bash "$HERE/run.sh"
step black libsys 600 bash "$HERE/libsys.sh"
step black multidylib 600 bash "$HERE/multidylib.sh"
step black bundle-run 300 env PART=run bash "$HERE/bundle.sh"
step black corpora 600 bash "$HERE/corpora.sh"
step white probes 1800 python3 -I "$HERE/probes.py" "$CI_OUT/probes-scratch"

echo "ci: set $SET: $ok ok, $bad fail$([ "$bad" = 0 ] || echo "; logs under $CI_OUT/fail/")"
[ "$bad" = 0 ]
