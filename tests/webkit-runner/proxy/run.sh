#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the checks built by build.sh in the guest, on the display of the calling environment (DISPLAY for X11, or
# WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland), and prints one result line per program.
#
#   run.sh <output directory of build.sh> [<check>...]
#
# The output directory must be visible in the guest under /Volumes/SystemRoot. Exit status: the number of programs
# that failed.
OUT=$(realpath "$1")
shift
failed=0
for p in "$OUT"/{i386,ppc}_proxy-{legacy,loading,printing,dom} "$OUT"/i386_proxy-modern; do
	[ -x "$p" ] || continue
	env=(/usr/bin/env)
	for v in DISPLAY WAYLAND_DISPLAY XDG_RUNTIME_DIR DARLING_APPKIT_BACKEND; do
		[ -n "${!v}" ] && env+=("$v=${!v}")
	done
	log=$(mktemp)
	darling shell "${env[@]}" "/Volumes/SystemRoot$p" "$@" </dev/null >"$log" 2>&1
	rc=$?
	if [ $rc -eq 0 ] && grep -q "^PASS, 0 failures" "$log"; then
		echo "$(basename "$p"): PASS"
	else
		echo "$(basename "$p"): FAIL (status $rc)"
		grep -E "^(FAIL|==)" "$log" | sed 's/^/    /'
		failed=$((failed + 1))
	fi
	rm -f "$log"
done
exit $failed
