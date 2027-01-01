#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The client without its check (a test of the test in machsrv_job.sh) must not outlive the script that built it: after a normal run,
# a failed step and an interrupt (INT, TERM, HUP) the temporary folder it was built in is gone. Only the refusal part runs.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
T="$(mktemp -d /tmp/machsrv_job_clean.XXXXXX)"
trap 'rm -rf "$T"' EXIT
fail=0
left() { find "$T" -mindepth 1 | head -3 | tr '\n' ' '; }
run() { # NAME INJECT: one run to the end with that injection; prints its exit status
	local rc=0; JOB_PARTIAL_OK=1 TMPDIR="$T" JOB_ONLY=refusal JOB_INJECT="$2" bash "$HERE/machsrv_job.sh" "$HOST_ARCH" > "$T.$1.out" 2>&1 || rc=$?
	echo "$rc"
}
rc="$(run normal "")"; [ "$rc" = 0 ] && [ -z "$(left)" ] || { echo "FAIL: normal run: rc $rc, left: $(left)"; fail=1; }
rc="$(run failed fail)"; [ "$rc" != 0 ] && [ -z "$(left)" ] || { echo "FAIL: failed step: rc $rc, left: $(left)"; fail=1; }
for sig in INT TERM HUP; do
	# perl gives the script a default INT: a background job of a script would otherwise ignore it
	JOB_PARTIAL_OK=1 TMPDIR="$T" JOB_ONLY=refusal JOB_INJECT=sleep perl -e '$SIG{INT}="DEFAULT"; exec "bash", @ARGV' "$HERE/machsrv_job.sh" "$HOST_ARCH" > "$T.$sig.out" 2>&1 &
	pid=$!
	for _ in $(seq 1 240); do [ -n "$(find "$T" -name client -type f 2> /dev/null)" ] && break; sleep 0.5; done
	[ -n "$(find "$T" -name client -type f 2> /dev/null)" ] || { echo "FAIL: $sig: the client was never built"; fail=1; }
	kill -"$sig" "$pid"; wait "$pid" 2> /dev/null || true
	[ -z "$(left)" ] || { echo "FAIL: $sig: left: $(left)"; fail=1; }
done
rm -f "$T".*.out
[ "$fail" = 0 ] && echo "machsrv_job_clean OK: no client without its check is left after a normal run, a failed step, INT, TERM and HUP"
exit "$fail"
