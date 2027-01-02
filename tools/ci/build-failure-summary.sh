#!/usr/bin/env bash
# build-failure-summary.sh <build log>: print, as Markdown for $GITHUB_STEP_SUMMARY, the first compiler, linker, CMake
# and test errors of a failed build with a few lines of context, so that the cause shows on the run page instead of
# somewhere in a log of several hundred thousand lines.
set -euo pipefail

log=${1:?usage: build-failure-summary.sh <build log>}

echo '### First build errors'
if [ ! -s "$log" ]; then
	echo "The build did not get far enough to write $log; see the failed step's log."
	exit 0
fi
echo '```'
grep -n -m 40 -E -B 3 -A 6 '(^|: )error: |Undefined symbols|^ld: [^w]|fatal error: |CMake Error|The following tests FAILED' "$log" \
	|| echo 'No compiler, linker, CMake or test error found; see the build step log.'
echo '```'
