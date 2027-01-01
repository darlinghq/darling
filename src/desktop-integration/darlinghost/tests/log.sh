#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The provider's log (provider/dh_log.c): the unit cases of tests/log_unit_test.c (a full pipe, the 256 lines, the two buckets, 8 threads that log under
# their own locks) and a grep case: no fprintf(stderr, fputs/fwrite to stderr, dprintf, write(2, perror or NSLog in the provider folder (any .c .h .m), except the lines before the service
# starts (marked "direct: before the service starts").
# Usage: log.sh [--asan | --tsan] [--only "unit grep"]   One line per case; exits 1 if a case failed or the count is not 27.
set -uo pipefail
D="$(cd "$(dirname "$0")/.." && pwd)"; EXPECT=27
. "$D/../../startup/mldr/macos/host/host_arch.sh"
SAN=(); MODES="unit grep"
while [ $# -gt 0 ]; do
	case "$1" in
	--asan) SAN=(-fsanitize=address,undefined -fno-sanitize-recover=undefined) ;; # a UBSan report ends the program, it does not only print
	--tsan) SAN=(-fsanitize=thread) ;;
	--only) shift; MODES=$1; EXPECT= ;;
	*) echo 'usage: log.sh [--asan | --tsan] [--only "unit grep"]' >&2; exit 2 ;;
	esac
	shift
done
export ASAN_OPTIONS=detect_leaks=0:symbolize=0 TSAN_OPTIONS=symbolize=0
RUN=$(mktemp -d "${TMPDIR:-/tmp}/dhlog.XXXXXX") || exit 2; n=0; bad=0
for m in $MODES; do
	case "$m" in
	unit)
		if ! clang -arch "$HOST_ARCH" -std=gnu11 -g -O1 -Wall -Wextra -Werror ${SAN[@]+"${SAN[@]}"} -I"$D/provider" "$D/tests/log_unit_test.c" -o "$RUN/unit" 2> "$RUN/build.log"; then echo "FAIL build unit (see $RUN/build.log)"; bad=$((bad + 1)); continue; fi
		perl -e 'alarm 40; exec @ARGV' "$RUN/unit" > "$RUN/unit.out" 2> "$RUN/unit.err"; rc=$?
		while IFS= read -r l; do case "$l" in "ok "*) n=$((n + 1)); echo "ok   ${l#ok }" ;; "FAIL "*) n=$((n + 1)); bad=$((bad + 1)); echo "$l" ;; esac; done < "$RUN/unit.out"
		[ $rc -eq 0 ] || { echo "FAIL unit: exit status $rc"; bad=$((bad + 1)); head -5 "$RUN/unit.err"; }
		n=$((n + 1)); if grep -qE 'runtime error:|ERROR: AddressSanitizer|WARNING: ThreadSanitizer|ERROR: LeakSanitizer' "$RUN"/unit.out "$RUN"/unit.err; then echo "FAIL unit: a sanitizer report in the output"; bad=$((bad + 1)); else echo "ok   unit: no sanitizer report in any output of the run"; fi ;;
	grep)
		hits=$(find "$D/provider" \( -name '*.c' -o -name '*.h' -o -name '*.m' -o -name '*.mm' -o -name '*.cpp' \) -print0 | xargs -0 grep -nE 'fprintf *\( *stderr|fputs *\([^)]*stderr|fwrite *\([^)]*stderr|\bdprintf *\(|\bwrite *\( *(2|STDERR_FILENO)|\bperror *\(|\bNSLog *\(|\bvfprintf *\( *stderr' 2> /dev/null |
			grep -v 'provider/dh_run\.c\|provider/dh_log\.[ch]' | grep -v 'direct: before the service starts' | sed 's|.*/provider/||' | head -5)
		n=$((n + 1)); if [ -z "$hits" ]; then echo "ok   grep: every log line of the provider and of the kinds goes through dh_log"; else echo "FAIL grep: a direct write to stderr: $hits"; bad=$((bad + 1)); fi
		n=$((n + 1)); if grep -q 'dh_log_ok' "$D"/provider/*.[ch]; then echo "FAIL grep: dh_log_ok is gone, guests' lines go through dh_log_guest"; bad=$((bad + 1)); else echo "ok   grep: no dh_log_ok left"; fi ;;
	esac
done
[ -z "$EXPECT" ] || [ "$n" -eq "$EXPECT" ] || { echo "FAIL expected $EXPECT cases, ran $n"; bad=$((bad + 1)); }
echo "log.sh: $n cases, $bad failed"; [ $bad -eq 0 ]
