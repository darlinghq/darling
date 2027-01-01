#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The stop core (macos/guest_stop.c, guest_thr.c) without an engine: release build check, unit rows, stress. Plain clang, both
# hosts (arch -x86_64 bash guest_stop_run.sh under Rosetta). Env: OUT (default build-macos/guest_stop), GS_SRC (directory of
# guest_stop.c and guest_thr.c, for mutants), GS_ONLY='U1 U2' (those rows only, no stress), GS_BUILD_ONLY=1.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
MLDR="$REPO/src/startup/mldr/macos"
SRC="${GS_SRC:-$MLDR}"
OUT="${OUT:-$REPO/build-macos/guest_stop}"
. "$MLDR/host/host_arch.sh"
OUT="$OUT/$HOST_ARCH"
mkdir -p "$OUT"
CC=(clang -arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -I"$SRC" -I"$MLDR" -I"$HERE")
TEST=(-DGUEST_STOP_TEST "$HERE/guest_stop_unit.c" "$SRC/guest_stop.c" "$SRC/guest_thr.c")
"${CC[@]}" "${TEST[@]}" -o "$OUT/guest_stop_unit"
"${CC[@]}" -g -fsanitize=address "${TEST[@]}" -o "$OUT/guest_stop_unit_asan" # U9
"${CC[@]}" "$HERE/guest_stop_stress.c" "$SRC/guest_stop.c" "$SRC/guest_thr.c" -o "$OUT/guest_stop_stress" # S1, no hooks
[ -z "${GS_BUILD_ONLY:-}" ] || exit 0

if [ -z "${GS_ONLY:-}" ]; then
	# the product build holds no hook
	"${CC[@]}" -c "$SRC/guest_stop.c" -o "$OUT/guest_stop.o"
	"${CC[@]}" -c "$SRC/guest_thr.c" -o "$OUT/guest_thr.o"
	SYMS="$(nm "$OUT/guest_stop.o" "$OUT/guest_thr.o")"
	case "$SYMS" in *gs_hook*|*gs_kill*) echo "FAIL: a test hook is in the product build"; exit 1;; esac
	# every access to the protocol's words is sequentially consistent
	! grep -nE '_explicit|memory_order|__ATOMIC_|__c11_' "$SRC/guest_stop.c" "$SRC/guest_thr.c" "$SRC/guest_stop.h" "$SRC/guest_thr.h" || { echo "FAIL: a weaker memory order"; exit 1; }
fi

RC=0
N=0
for r in ${GS_ONLY:-$("$OUT/guest_stop_unit" --rows)}; do
	bin="$OUT/guest_stop_unit"
	[ "$r" != U9 ] || bin="$OUT/guest_stop_unit_asan"
	st=0
	out="$(ASAN_OPTIONS=abort_on_error=0:exitcode=66:symbolize=0 "$bin" "$r" 2>&1)" || st=$?
	N=$((N + 1))
	if [ "$st" = 0 ] && [[ "$out" =~ (^|$'\n')"ok $r checks="[1-9] ]]; then
		echo "$out"
	else
		echo "FAIL $r (status $st)"
		echo "$out" | head -20
		RC=1
	fi
done
[ "$N" -gt 0 ] || { echo "FAIL: no row ran"; exit 1; }
if [ -z "${GS_ONLY:-}" ]; then
	for threads in 8 70; do
		st=0
		out="$("$OUT/guest_stop_stress" "$threads" 1500 2>&1)" || st=$?
		echo "$out"
		[ "$st" = 0 ] && [[ "$out" == *"ok S1 threads=$threads "* ]] || { echo "FAIL S1 (status $st)"; RC=1; }
	done
fi
[ "$RC" = 0 ] && echo "guest_stop: $N rows OK ($HOST_ARCH)"
exit "$RC"
