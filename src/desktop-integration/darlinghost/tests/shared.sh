#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Proof of include/dh_shared.h: shared_test.c on arm64 and x86_64 (Rosetta) in ordinary memory and in the cache modes a guest can set (IO, WCOMB,
# POSTED, RT), and a look at the object code: no call of memcpy, memset or bzero, and no paired, vector or string access, which the shared side
# must not see. Usage: shared.sh [--host ARCH] (one architecture). Prints ok or FAIL per case; exits 1 if one failed.
set -uo pipefail
D="$(cd "$(dirname "$0")/.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"; . "$REPO/src/startup/mldr/macos/host/host_arch.sh"
ARCHS=(arm64 x86_64); [ "${1:-}" = --host ] && ARCHS=("$2")
RUN="${SHARED_RUN:-$(mktemp -d "${TMPDIR:-/tmp}/shared.XXXXXX")}"; n=0; bad=0
check() { n=$((n + 1)); if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: got $2, want $3"; bad=$((bad + 1)); fi; }
for a in "${ARCHS[@]}"; do
	arch -"$a" /usr/bin/true 2> /dev/null || { echo "n/a: cannot run $a programs"; continue; }
	clang -arch "$a" -O2 -g -Wall -Wextra -Werror -I"$D/include" -I"$D/tests" "$D/tests/shared_test.c" -o "$RUN/t-$a" 2> "$RUN/build-$a.log" || { check "$a: build" failed ok; continue; }
	perl -e 'alarm 300; exec @ARGV' "$RUN/t-$a" > "$RUN/out-$a" 2>&1
	check "$a: dh_shared_test ran and every case passed" "$(grep -c '^ok' "$RUN/out-$a"):$(grep -c '^FAIL' "$RUN/out-$a")" 6:0
	grep '^FAIL' "$RUN/out-$a"
	clang -arch "$a" -O2 -I"$D/include" -c "$D/tests/shared_obj.c" -o "$RUN/o-$a.o" || { check "$a: object" failed ok; continue; }
	otool -arch "$a" -tv "$RUN/o-$a.o" > "$RUN/o-$a.s" 2> /dev/null
	case "$a" in
	arm64) bad_re='\b(ldp|stp|ldnp|stnp|ld1|st1|ldr[ \t]+[qdsv][0-9]|str[ \t]+[qdsv][0-9])\b|bl[ \t]+_(memcpy|memmove|memset|bzero)|\b(ldxr|stxr|ldaxr|stlxr|ldadd|swp|cas)' ;;
	x86_64) bad_re='movups|movdqu|movaps|movdqa|rep|xchg|lock|cmpxchg|_(memcpy|memmove|memset|bzero)' ;;
	esac
	check "$a: the object code has no call of memcpy or memset, no paired, vector, string or atomic access" "$(grep -Ec "$bad_re" "$RUN/o-$a.s")" 0
	check "$a: and it has no undefined symbol" "$(nm -u "$RUN/o-$a.o" | wc -l | tr -d ' ')" 0
done
echo "== $n cases, $bad failed"; [ $bad -eq 0 ]
