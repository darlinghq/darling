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
mutate "scale without the counter's shift" '/ (freq << tsc_scale << c->shift));' '/ (freq << c->shift));'
mutate "no base for the nanoseconds" 'c->ns_base = (uint64_t)((unsigned __int128)ticks * 1000000000u / freq);' 'c->ns_base = 0;'
mutate "generation zero" 'page, 0x68, 1, 4)' 'page, 0x68, 0, 4)'
mutate "continuous time may shrink" 'while (ns >= old + 1000000 &&' 'while (ns != old &&'
mutate "no boot time" '__atomic_store_n(boot,' '__atomic_store_n(cont + 2,'
mutate "boot time only with sleep" 'if (__atomic_load_n(boot,' 'if (ns >= old + 1000000 && __atomic_load_n(boot,'
mutate "two clock reads, unchecked" 'if (b - a <= c->freq / 50000) {' 'if (b >= a) {'
mutate "a bad sample after the last try" $'			return;\n		}\n	}' $'			return;\n		}\n		if (i == 7) guest_commpage_set_times(page, c, continuous - a, GUEST_COMMPAGE_BOOTTIME());\n	}'
mutate "read-only alias" 'VM_PROT_READ | VM_PROT_WRITE) != KERN_SUCCESS' 'VM_PROT_READ) != KERN_SUCCESS'
mutate "alias is a copy" '(mach_vm_address_t)page, FALSE,' '(mach_vm_address_t)page, TRUE,'
echo "guest_commpage: ok"
