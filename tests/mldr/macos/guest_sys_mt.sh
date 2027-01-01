#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# guest_sys_mt_test under ThreadSanitizer on the host arch (arch -x86_64 /bin/bash guest_sys_mt.sh under Rosetta), and the hand
# mutations that take the fd lock away from one function: each must end in a ThreadSanitizer race report, exit 66.
# Scratch dir under $TMPDIR, removed on exit. Env: MUT=0 skips the mutations.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MLDR="$HERE/../../../src/startup/mldr/macos"
. "$MLDR/host/host_arch.sh"
D="$(mktemp -d "${TMPDIR:-/tmp}/gsmt.XXXXXX")"
trap 'rm -rf "$D"' EXIT

build() { # GUEST_SYS_SRC OUT
	clang -arch "$HOST_ARCH" -O2 -g -fsanitize=thread -Wall -Wextra -Werror -I"$MLDR" -o "$2" "$HERE/guest_sys_mt_test.c" "$1" "$MLDR/winalloc.c"
}
run() { TSAN_OPTIONS=abort_on_error=0:exitcode=66:halt_on_error=1:io_sync=0:symbolize=0 "$@" > "$D/out" 2>&1; }
passes() { # BINARY [STORM]
	local rc=0
	run "$@" || rc=$?
	grep '^ok\|^FAIL' "$D/out" || true
	{ [ "$rc" = 0 ] && grep -q '^ok guest_sys_mt ' "$D/out"; } || { echo "FAIL: control ${2:-mix} (rc=$rc)"; head -20 "$D/out"; exit 1; }
}

build "$MLDR/guest_sys.c" "$D/t"
for s in "" dup2 close own_fd host_fd; do passes "$D/t" $s; done
[ "${MUT:-1}" = 1 ] || exit 0

# name|function: its fd_lock and fd_unlock are removed, and the storm of that name must report the race
for m in "dup2|int guest_sys_dup2(" "close|int guest_sys_close(" "own_fd|int guest_sys_own_fd(" "host_fd|int guest_sys_host_fd("; do
	name="${m%%|*}"
	python3 -I - "$MLDR/guest_sys.c" "$D/m.c" "${m#*|}" <<'PY'
import sys
s = open(sys.argv[1]).read()
head = "\n" + sys.argv[3]
assert s.count(head) == 1, "function not unique: " + sys.argv[3]
i = s.index(head)
j = s.index("\n}\n", i)
body = s[i:j]
assert body.count("fd_lock();") == 1 and body.count("fd_unlock();") == 1, "no lock to remove"
open(sys.argv[2], "w").write(s[:i] + body.replace("fd_lock();", "").replace("fd_unlock();", "") + s[j:])
PY
	build "$D/m.c" "$D/m" || { echo "FAIL: mutant '$name' does not compile"; exit 1; }
	for _ in 1 2 3 4 5; do
		rc=0; run "$D/m" "$name" || rc=$?
		{ [ "$rc" = 66 ] && grep -q 'WARNING: ThreadSanitizer: data race' "$D/out"; } || { echo "FAIL: mutant '$name' (rc=$rc)"; head -20 "$D/out"; exit 1; }
	done
	echo "  caught 5/5 (rc=66): $name"
done
echo "guest_sys_mt: ok ($HOST_ARCH)"
