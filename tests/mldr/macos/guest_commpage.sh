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
# the counter's patch has the same address of the timebase offset as the host's seam
same_offset() { # PATCH
	a="$(sed -n 's/^#define HA_CLOCK_OFFSET_ADDR 0x\([0-9A-F]*\)ull$/\1/p' "$MLDR/host/ha_clock.h")"
	[ -n "$a" ] && grep -q "TMP1, 0x${a}ULL)" "$1"
}
PATCH="$MLDR/../emu/fex/macos/patches/0004-apple-guest-clock.patch"
same_offset "$PATCH" || { echo "FAIL: patch 0004 and host/ha_clock.h differ in the timebase offset address"; exit 1; }
sed 's/FC088ULL/FC090ULL/' "$PATCH" > "$D/p.patch"
! same_offset "$D/p.patch" || { echo "FAIL: another address in patch 0004 is not noticed"; exit 1; }
echo "  ok: patch 0004 reads the offset address of host/ha_clock.h"
# no emulation host makes the call that writes slot 8 itself: it goes through guest_zone.h, which the slot rows test
no_own_gettimeofday() { ! grep -qE '(^|[^_[:alnum:]])gettimeofday[(]' "$1"; }
for h in "$MLDR/../emu/fex/macos/fex_host.cpp" "$HERE/ppcguest/ppcg_host.c"; do
	no_own_gettimeofday "$h" || { echo "FAIL: ${h##*/} calls gettimeofday itself"; exit 1; }
	sed 's/guest_tod(&tv)/gettimeofday(\&tv, \&tz)/' "$h" > "$D/host.c"
	! no_own_gettimeofday "$D/host.c" || { echo "FAIL: the old call planted in ${h##*/} is not noticed"; exit 1; }
	echo "  ok: ${h##*/} takes the time of day from guest_zone.h"
done
[ "${MUT:-1}" = 1 ] || exit 0

mutate() { # name old new [header]
	rm -f "$D"/guest_*.h
	python3 -I - "$MLDR/${4:-guest_commpage.h}" "$D/${4:-guest_commpage.h}" "$2" "$3" <<'PY'
import sys
s = open(sys.argv[1]).read()
assert s.count(sys.argv[3]) == 1, "pattern not unique: " + sys.argv[3]
open(sys.argv[2], "w").write(s.replace(sys.argv[3], sys.argv[4]))
PY
	[ -f "$D/guest_commpage.h" ] || cp "$MLDR/guest_commpage.h" "$D/"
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
mutate "a bad sample after the last try" $'			return true;\n		}\n	}' $'			return true;\n		}\n		if (i == 7) guest_commpage_set_times(page, c, continuous - a, GUEST_COMMPAGE_BOOTTIME());\n	}'
mutate "read-only alias" 'VM_PROT_READ | VM_PROT_WRITE) != KERN_SUCCESS' 'VM_PROT_READ) != KERN_SUCCESS'
mutate "alias is a copy" '(mach_vm_address_t)page, FALSE,' '(mach_vm_address_t)page, TRUE,'
mutate "one refresh at start" 'if (guest_commpage_refresh(page, c)) return true;' 'return guest_commpage_refresh(page, c) || true;'
mutate "no check of the counter at start" 'if (t + slack < a || t > b + slack) return' 'if ((void)t, (void)slack, (void)b, (void)a, 0) return'
mutate "no check of the boot time at start" 'return "the commpage boot time does not match kern.boottime";' 'return NULL;'
mutate "time of day and absolute time read apart" 'if (GUEST_COMMPAGE_TICKS() - a <= c->freq / 50000 || i == 999) {' 'if (GUEST_COMMPAGE_TICKS() >= a || i == 999) {'
[ "$HOST_ARCH" = x86_64 ] || mutate "the zone read on the guest thread" 'return pthread_create(&t, NULL, guest_zone_thread, tz) || pthread_join(t, &failed) || failed;' '(void)t; (void)failed; return guest_zone_thread(tz) != NULL;' guest_zone.h
[ "$HOST_ARCH" = x86_64 ] || mutate "gettimeofday with a zone for the time" 'return gettimeofday(tv, NULL);' 'struct timezone z; return gettimeofday(tv, &z);' guest_zone.h
mutate "the zone never read" 'return gettimeofday(&tv, (struct timezone *)tz) ? tz : NULL;' 'return gettimeofday(&tv, NULL) ? tz : NULL;' guest_zone.h
echo "guest_commpage: ok"
