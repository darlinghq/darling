#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# guest_commpage_test on every host arch, and the mutations of guest_commpage.h it must catch. Env: MUT=0 skips them.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MLDR="$HERE/../../../src/startup/mldr/macos"
. "$MLDR/host/host_arch.sh"
D="$(mktemp -d "${TMPDIR:-/tmp}/gcp.XXXXXX")"
trap 'rm -rf "$D"' EXIT
build() { # ARCH HEADER_DIR OUT
	cc -arch "$1" -O2 -Wall -Wextra -Werror -I"$2" -I"$MLDR" -o "$3" "$HERE/guest_commpage_test.c"
}
legs=("$HOST_ARCH")
if [ "$HOST_ARCH" != x86_64 ]; then
	arch -x86_64 /usr/bin/true > /dev/null 2>&1 || { echo "FAIL: Rosetta 2 is absent: the x86_64 leg cannot run" >&2; exit 3; }
	legs+=(x86_64)
fi
for a in "${legs[@]}"; do
	build "$a" "$MLDR" "$D/t_$a"
	run=(); [ "$a" = "$HOST_ARCH" ] || run=(arch -"$a")
	echo "== $a"; "${run[@]+"${run[@]}"}" "$D/t_$a"
done
[ "${MUT:-1}" = 1 ] || exit 0

mutate() { # name old new
	python3 -I - "$MLDR/guest_commpage.h" "$D/guest_commpage.h" "$2" "$3" <<'PY'
import sys
s = open(sys.argv[1]).read()
assert s.count(sys.argv[3]) == 1, "pattern not unique: " + sys.argv[3]
open(sys.argv[2], "w").write(s.replace(sys.argv[3], sys.argv[4]))
PY
	build "$HOST_ARCH" "$D" "$D/m" || { echo "FAIL: mutant '$1' does not compile"; exit 4; }
	local rc=0
	"$D/m" > "$D/m.out" 2>&1 || rc=$?
	[ "$rc" = 1 ] && grep -q '^FAIL' "$D/m.out" || { echo "FAIL: mutant '$1' was not caught by a check (rc=$rc)"; exit 5; }
	echo "  caught: $1"
}
echo "== mutations"
mutate "old version" 'page, 0x1e, 14, 2)' 'page, 0x1e, 13, 2)'
mutate "host page shift" 'page, 0x4e, 12, 1)' 'page, 0x4e, 14, 1)'
mutate "no kernel page shift" '0x4d, 12, 1)' '0x4d, 0, 1)'
mutate "not translated" '0x4000000000000000ull | 0x80u' '0x80u'
mutate "no CPU count in the capabilities" '| (uint64_t)ncpus << 16' ''
mutate "CPU count not capped" 'host->ncpus > 0xff ? 0xff : host->ncpus' 'host->ncpus'
mutate "SSE3 and FMA swapped" '{ 0x8, 1, 0 }' '{ 0x8, 1, 12 }'
mutate "AVX2 from leaf 1" '{ 0x20000000, 3, 5 }' '{ 0x20000000, 1, 5 }'
mutate "active and physical swapped" 'page, 0x34, host->active' 'page, 0x34, host->physical'
mutate "64-bit signature for i386" 'is32 ? "commpage 32-bit"' 'is32 ? "commpage 64-bit"'
mutate "memory size cut to 32 bits" 'host->memsize, 8)' 'host->memsize, 4)'
echo "guest_commpage: ok"
