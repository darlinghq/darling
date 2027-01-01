#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The hostile guest of win_fuzz.c against an on-screen provider with ASan and UBSan. Usage: win_fuzz.sh WORKDIR [ROUNDS] [SEED...]
# A run is good when the guest says ok, the provider ended by dh-run's word only, and its log has no sanitizer report.
D=$(cd "$(dirname "$0")/../.." && pwd); O=$1; N=${2:-4000}; shift 2; [ $# -gt 0 ] || set -- 1 2 3; mkdir -p "$O"; bad=0
"$D/tools/build_host.sh" arm64 "$O" -g -fsanitize=address,undefined -fno-omit-frame-pointer > "$O/build.log" 2>&1 || { tail "$O/build.log"; exit 2; }
clang -O1 -g -Wall -Wextra -I"$D/include" -I"$D/provider" "$D/tests/window/win_fuzz.c" "$D/provider/dh_bootstrap_raw.c" -o "$O/win_fuzz" || exit 2
# These guests are Mac programs without a window, so launch's first_window.sh cannot start them: a home and a temporary folder of their own, set here.
mkdir -p "$O/home" "$O/tmp"; export HOME=$O/home CFFIXED_USER_HOME=$O/home TMPDIR=$O/tmp/
for s in "$@"; do
	"$O/dh-run" --no-activate --provider "$O/dh-provider" -- "$O/win_fuzz" "$s" "$N" > "$O/out$s" 2> "$O/err$s"; rc=$?
	rep=$(grep -c 'Sanitizer\|runtime error:' "$O/err$s")
	cat "$O/out$s"; if [ $rc = 0 ] && [ "$rep" = 0 ] && grep -q '^ok' "$O/out$s"; then echo "ok   seed $s: no sanitizer report"; else echo "FAIL seed $s: status $rc, $rep report lines, see $O/err$s"; bad=1; fi
done
exit $bad
