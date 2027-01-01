#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# guest_sys_win_test on every host arch (the native one, then x86_64 under Rosetta when the host is arm64), and the hand
# mutations of guest_sys.c it must catch. Scratch dir under $TMPDIR, removed on exit. Env: MUT=0 skips the mutations.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MLDR="$HERE/../../../src/startup/mldr/macos"
. "$MLDR/host/host_arch.sh"
D="$(mktemp -d "${TMPDIR:-/tmp}/gswin.XXXXXX")"
trap 'rm -rf "$D"' EXIT
CF=(-O2 -Wall -Wextra -Werror -Dgmem_map=fake_gmem_map -Dgmem_unmap=fake_gmem_unmap -Dgmem_protect=fake_gmem_protect)

build() { # ARCH GUEST_SYS_SRC OUT
	cc -arch "$1" "${CF[@]}" -I"$MLDR" -o "$3" "$HERE/guest_sys_win_test.c" "$2" "$MLDR/winalloc.c"
}
legs=("$HOST_ARCH")
if [ "$HOST_ARCH" != x86_64 ]; then
	arch -x86_64 /usr/bin/true > /dev/null 2>&1 || { echo "FAIL: Rosetta 2 is absent: the x86_64 leg cannot run" >&2; exit 3; }
	legs+=(x86_64)
fi
for a in "${legs[@]}"; do
	build "$a" "$MLDR/guest_sys.c" "$D/t_$a"
	run=(); [ "$a" = "$HOST_ARCH" ] || run=(arch -"$a")
	echo "== $a"; timeout 120 "${run[@]+"${run[@]}"}" "$D/t_$a" || { echo "FAIL: $a leg (rc=$?; 124: no result in 120 s)"; exit 4; }
done
[ "${MUT:-1}" = 1 ] || exit 0

# name, then old new pairs: the edits of one mutant of guest_sys.c; the test must fail, not the compiler
mutate() {
	local name="$1"
	shift
	python3 -I - "$MLDR/guest_sys.c" "$D/m.c" "$@" <<'PY'
import sys
s = open(sys.argv[1]).read()
for old, new in zip(sys.argv[3::2], sys.argv[4::2]):
    assert s.count(old) == 1, "pattern not unique: " + old
    s = s.replace(old, new)
open(sys.argv[2], "w").write(s)
PY
	build "$HOST_ARCH" "$D/m.c" "$D/m" || { echo "FAIL: mutant '$name' does not compile"; exit 4; }
	local rc=0
	timeout 120 "$D/m" > "$D/m.out" 2>&1 || rc=$?
	[ "$rc" != 0 ] || { echo "FAIL: mutant '$name' was not caught"; exit 5; }
	[ "$rc" != 124 ] || { echo "FAIL: mutant '$name' only timed out"; exit 5; }
	grep -q '^FAIL\|^winalloc: ' "$D/m.out" || { echo "FAIL: mutant '$name' died without a message (rc=$rc)"; exit 5; }
	echo "  caught (rc=$rc): $name"
}
echo "== mutations"
mutate "munmap without win_free" $'\t\twin_free(addr, rlen, GS_OWNER_DYING);\n' ''
mutate "fixed map without win_reserve" 'int wr = win_reserve(at, rlen, WIN_OWNER_GUEST);' 'int wr = 0;'
mutate "win_alloc result discarded" 'win_alloc(rlen, unit, WIN_OWNER_GUEST, &at) != 0' 'win_alloc(rlen, unit, WIN_OWNER_GUEST, &(uint64_t){ 0 }) != 0'
mutate "rollback win_free dropped" $'\t\tif (r < 0) win_free(at, rlen, WIN_OWNER_ANY);\n\t\twin_unlock();' $'\t\twin_unlock();'
mutate "win_free after a refused gmem_unmap" $'\tif (r < 0) return (int)-r;\n\tif (dying) {' $'\tif (r < 0) { win_lock(); win_free(addr, rlen, WIN_OWNER_ANY); win_unlock(); return (int)-r; }\n\tif (dying) {'
mutate "win_free after a refused gmem_unmap (MAP_FIXED rollback)" 'if (!wr && r < 0 && ur == 0) win_free' 'if (!wr && r < 0 && ((void)ur, 1)) win_free'
mutate "munmap frees with WIN_OWNER_GUEST" 'win_free(addr, rlen, GS_OWNER_DYING);' 'win_free(addr, rlen, WIN_OWNER_GUEST);'
mutate "vm_alloc ignores align" 'win_alloc(rlen, align, WIN_OWNER_GUEST, &req)' 'win_alloc(rlen, GMEM_PAGE, WIN_OWNER_GUEST, &req)'
mutate "vm_alloc without win_reserve" 'r >= 0 && win_reserve(req, rlen, WIN_OWNER_GUEST) != 0)' 'r >= 0 && 0)'
mutate "win_free before the hook" $'\twin_unlock();\n\tguest_sys_invalidate(gs, addr, rlen); /* whatever r is: gmem can fail after it unmapped */\n\tif (r < 0) return (int)-r;\n\tif (dying) {\n\t\twin_lock();\n\t\twin_free(addr, rlen, GS_OWNER_DYING);\n\t\twin_unlock();\n\t}\n' $'\tif (dying) win_free(addr, rlen, GS_OWNER_DYING);\n\twin_unlock();\n\tguest_sys_invalidate(gs, addr, rlen);\n\tif (r < 0) return (int)-r;\n'
mutate "no win_lock in guest_sys_mmap" $'\t} else {\n\t\twin_lock();\n\t\tif (win_alloc' $'\t} else {\n\t\tif (win_alloc'
mutate "hook not called after an anywhere mmap" $'\t\tif (r >= 0) guest_sys_invalidate(gs, at, rlen); /* the decoder may have cached this range as not executable */\n' ''
mutate "hook not called after vm_alloc" $'\tguest_sys_invalidate(gs, req, rlen); /* the decoder may have cached this range as not executable */\n' ''
mutate "hook called with win_lock held" $'\t\twin_unlock();\n\t\tif (r >= 0) guest_sys_invalidate(gs, at, rlen);' $'\t\tif (r >= 0) guest_sys_invalidate(gs, at, rlen);\n\t\twin_unlock();'
mutate "vm_alloc fixed: map and reserve not one step" $'\t\tif (r >= 0 && win_reserve(req, rlen, WIN_OWNER_GUEST) != 0)' $'\t\t{ extern void test_gap(void); win_unlock(); test_gap(); win_lock(); }\n\t\tif (r >= 0 && win_reserve(req, rlen, WIN_OWNER_GUEST) != 0)'
mutate "image not reserved" $'\tint r = win_reserve(addr, len, WIN_OWNER_GUEST);\n\twin_unlock();\n\treturn r == 0 ? 0 : r == WIN_ETABLE || r == WIN_ENOMEM ? ENOMEM : EINVAL;' $'\tint r = 0; (void)addr; (void)len;\n\twin_unlock();\n\treturn r == 0 ? 0 : r == WIN_ETABLE || r == WIN_ENOMEM ? ENOMEM : EINVAL;'
mutate "align checked after the length" $'\tif (anywhere) {\n\t\tif (!align) align = GMEM_PAGE;\n\t\tif ((align & (align - 1)) || align < GMEM_PAGE) return EINVAL;\n\t}\n\tif (len == 0 || rlen < len) return ENOMEM;' $'\tif (len == 0 || rlen < len) return ENOMEM;\n\tif (anywhere) {\n\t\tif (!align) align = GMEM_PAGE;\n\t\tif ((align & (align - 1)) || align < GMEM_PAGE) return EINVAL;\n\t}'
mutate "munmap: final free of any owner" 'win_free(addr, rlen, GS_OWNER_DYING);' 'win_free(addr, rlen, WIN_OWNER_ANY);'
mutate "munmap: no retag to dying" 'bool dying = r == 0 && win_reserve(addr, rlen, GS_OWNER_DYING) == 0;' 'bool dying = r == 0;'
mutate "vm_alloc fixed: no capacity check before the map" 'if (win_nranges() + 2 > win_capacity()) {' 'if (0) {'
# the slot: the overlap test itself, then each call that must make it
mutate "slot: the slot end counts as inside" 'addr < gs->slot + gs->slot_len &&' 'addr <= gs->slot + gs->slot_len &&'
mutate "slot: the slot start counts as outside" 'len > gs->slot - addr)' 'len >= gs->slot - addr)'
mutate "slot: only the start tested" 'addr < gs->slot + gs->slot_len && (addr >= gs->slot || len > gs->slot - addr)' 'addr < gs->slot + gs->slot_len && addr >= gs->slot'
mutate "slot: only the last byte tested" 'addr < gs->slot + gs->slot_len && (addr >= gs->slot || len > gs->slot - addr)' 'addr + len - 1 >= gs->slot && addr + len - 1 < gs->slot + gs->slot_len'
mutate "slot: a wrapping sum" '(addr >= gs->slot || len > gs->slot - addr)' 'addr + len > gs->slot'
mutate "slot: mmap does not test" '!guest_sys_in_window(gs, addr, rlen) || guest_sys_hits_slot(gs, addr, rlen)) return ENOMEM;' '!guest_sys_in_window(gs, addr, rlen)) return ENOMEM;'
mutate "slot: munmap does not test" '!guest_sys_in_window(gs, addr, rlen) || guest_sys_hits_slot(gs, addr, rlen)) return EINVAL;' '!guest_sys_in_window(gs, addr, rlen)) return EINVAL;'
mutate "slot: vm_alloc does not test" ' || guest_sys_hits_slot(gs, req, rlen)) return EINVAL;' ') return EINVAL;'
mutate "slot: mprotect does not test" ' || guest_sys_hits_slot(gs, addr, plen)) return ENOMEM;' ') return ENOMEM;'
mutate "slot: mmap tests after the reserve" '|| guest_sys_hits_slot(gs, addr, rlen)) return ENOMEM;' ') return ENOMEM;' \
	$'int wr = win_reserve(at, rlen, WIN_OWNER_GUEST);' $'int wr = win_reserve(at, rlen, WIN_OWNER_GUEST);\n\t\tif (guest_sys_hits_slot(gs, at, rlen)) { win_unlock(); return ENOMEM; }'
mutate "slot: munmap tests after the unmap" '|| guest_sys_hits_slot(gs, addr, rlen)) return EINVAL;' ') return EINVAL;' \
	$'\tlong r = gmem_unmap((uint64_t)gs->win + addr, rlen);\n' $'\tlong r = gmem_unmap((uint64_t)gs->win + addr, rlen);\n\tif (guest_sys_hits_slot(gs, addr, rlen)) { win_unlock(); return EINVAL; }\n'
mutate "mprotect: window check with a wrapping sum" '!guest_sys_in_window(gs, addr, plen) ||' 'addr + plen > gs->win_size ||'
mutate "mprotect: length not rounded" 'const uint64_t plen = (len + GMEM_PAGE - 1) & ~(uint64_t)(GMEM_PAGE - 1);' 'const uint64_t plen = len;'
mutate "mprotect: no win_lock" $'\twin_lock(); /* so that the hole inside another thread\'s MAP_FIXED is never seen */\n\tlong r = gmem_protect((uint64_t)gs->win + addr, plen, (unsigned)(prot & 3) | (prot & 4 ? GMEM_PROT_READ : 0));\n\twin_unlock();\n' $'\tlong r = gmem_protect((uint64_t)gs->win + addr, plen, (unsigned)(prot & 3) | (prot & 4 ? GMEM_PROT_READ : 0));\n'
mutate "mprotect: hook with win_lock held" $'\twin_unlock();\n\tif (r >= 0 || r == GMEM_EIO) guest_sys_invalidate(gs, addr, plen); /* any change, also a half-done one: FEX runs non-executable pages too */\n' $'\tif (r >= 0 || r == GMEM_EIO) guest_sys_invalidate(gs, addr, plen);\n\twin_unlock();\n'
mutate "mprotect: no hook after a half-done change" 'if (r >= 0 || r == GMEM_EIO) guest_sys_invalidate(gs, addr, plen);' 'if (r >= 0) guest_sys_invalidate(gs, addr, plen);'
mutate "alias: a range past its page is translated" 'off < GMEM_PAGE && len <= GMEM_PAGE - off' '((void)len, off < GMEM_PAGE)'
mutate "alias: none still translates" 'gs->alias && off < GMEM_PAGE' 'off < GMEM_PAGE'
mutate "alias: the offset is lost" '? gs->slot + off : g;' '? gs->slot : g;'
mutate "alias: guest_sys_ptr does not translate" $'\tg = guest_sys_xlate(gs, g, len);\n' ''
mutate "slot: a range that wraps over it is missed" '(wraps || (' '(((void)wraps, false) || ('
mutate "mprotect: zero length before protection and alignment" $'\tif ((prot & ~7ull) || ((prot & 2) && (prot & 4))) return EINVAL;\n' $'\tif (!len) return 0;\n\tif ((prot & ~7ull) || ((prot & 2) && (prot & 4))) return EINVAL;\n'
mutate "mprotect: slot tested before the protection" $'\tif ((prot & ~7ull) || ((prot & 2) && (prot & 4))) return EINVAL;\n' $'\tif (guest_sys_hits_slot(gs, addr, len)) return ENOMEM;\n\tif ((prot & ~7ull) || ((prot & 2) && (prot & 4))) return EINVAL;\n'
mutate "mmap: slot tested before W+X" 'if ((prot & 2) && (prot & 4)) return EACCES;' $'if ((flags & GS_MAP_FIXED) && guest_sys_hits_slot(gs, addr, rlen)) return ENOMEM;\n\tif ((prot & 2) && (prot & 4)) return EACCES;'
mutate "mprotect: window base dropped" 'long r = gmem_protect((uint64_t)gs->win + addr,' 'long r = gmem_protect(addr,'
mutate "mprotect: hook for a flat image" 'return mprotect(guest_sys_ptr(gs, addr, len), len, (int)prot) != 0 ? errno : 0;' 'return mprotect(guest_sys_ptr(gs, addr, len), len, (int)prot) != 0 ? errno : (guest_sys_invalidate(gs, addr, len), 0);'
echo "guest_sys_win: ok"
