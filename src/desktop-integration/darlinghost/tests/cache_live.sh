#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# cache_live.c: a second process changes the cache mode of the ring's memory while the ring runs. Three cases: the
# ring survives, and a planted memcpy (PLANT=1) and a planted atomic add (PLANT=2) end in SIGBUS or SIGILL.
set -uo pipefail
D="$(cd "$(dirname "$0")/.." && pwd)"; SECS=${SECS:-3}; T=$(mktemp -d "${TMPDIR:-/tmp}/cachelive.XXXXXX"); bad=0
for p in 0 1 2; do
	clang -O2 -Wall -Wextra -Werror -DPLANT=$p -I"$D/include" -I"$D/tests" "$D/tests/cache_live.c" -o "$T/cl$p" || { echo "FAIL build $p"; bad=1; continue; }
	"$T/cl$p" "$SECS" > "$T/out$p" 2>&1; rc=$?
	case $p in
	0) [ $rc = 0 ] && echo "ok   ring survives a guest that changes the cache mode: $(cat "$T/out0")" || { echo "FAIL survives: status $rc: $(cat "$T/out0")"; bad=1; } ;;
	*) [ $rc = 138 ] || [ $rc = 132 ] || [ $rc = 139 ] && echo "ok   planted defect $p ends in a signal (status $rc)" || { echo "FAIL planted defect $p: status $rc"; bad=1; } ;;
	esac
done
rm -rf "$T"; echo "== 3 cases, $bad failed"; exit $bad
