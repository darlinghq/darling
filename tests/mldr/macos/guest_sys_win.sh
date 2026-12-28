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
CF=(-O2 -Wall -Wextra -Werror -Dgmem_map=fake_gmem_map -Dgmem_unmap=fake_gmem_unmap)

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
	echo "== $a"; "${run[@]+"${run[@]}"}" "$D/t_$a"
done
[ "${MUT:-1}" = 1 ] || exit 0

# name|old|new: one edit of guest_sys.c each; the test must fail, not the compiler
mutate() {
	local name="$1" old="$2" new="$3"
	python3 -I - "$MLDR/guest_sys.c" "$D/m.c" "$old" "$new" <<'PY'
import sys
s = open(sys.argv[1]).read()
assert s.count(sys.argv[3]) == 1, "pattern not unique: " + sys.argv[3]
open(sys.argv[2], "w").write(s.replace(sys.argv[3], sys.argv[4]))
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
echo "guest_sys_win: ok"
