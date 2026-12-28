#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# -O2 guest test under dyld + launch for aligned_alloc, valloc, reallocf, rand_r,
# strings.h include guard safety, export parity (406), and mutation probes.
. "$(dirname "$0")/mach_common.sh"
DYLD_DIR="$REPO/src/startup/mldr/macos/dyld-port"
PREBUILT_DYLD_DIR="${PREBUILT_DYLD_DIR:-${DYLD_OUT:-$REPO/build-macos/dyld/out}}"
TM="$OUT/libsystem/helpers_rt"
R="$TM/root"
cleanup() {
	if [ -n "${OUT:-}" ]; then
		rm -rf "$OUT/libsystem"/msrc_hlp_* "$OUT/libsystem"/mm_hlp_*
	fi
}
trap cleanup EXIT
mach_build

echo "== link-time facts & parity"
[ -z "$(nm -u "$MD/libSystem.B.dylib")" ] || { echo "FAIL: undefined symbols in libSystem.B.dylib"; exit 5; }
rb_lines="$(otool -l "$MD/libSystem.B.dylib" | grep -E 'rebase_size|bind_size')"
[ "$(printf '%s\n' "$rb_lines" | wc -l | tr -d ' ')" -eq 4 ] || { echo "FAIL: expected 4 rebase/bind size lines"; exit 5; }
printf '%s\n' "$rb_lines" | grep -qv ' 0$' && { echo "FAIL: non-zero rebase/bind size"; exit 5; }
tbd_cnt="$(python3 -I "$LIBSYS_DIR/tbd_symbols.py" "$LIBSYS_DIR/libSystem.tbd" | wc -l | tr -d ' ')"
exp_cnt="$(nm -gU "$MD/libSystem.B.dylib" | wc -l | tr -d ' ')"
tbd_syms="$(python3 -I "$LIBSYS_DIR/tbd_symbols.py" "$LIBSYS_DIR/libSystem.tbd" | LC_ALL=C sort | tr '\n' ' ')"
exp_syms="$(nm -gU "$MD/libSystem.B.dylib" | awk '{print $3}' | LC_ALL=C sort | tr '\n' ' ')"
[ "$tbd_cnt" = 406 ] && [ "$exp_cnt" = 406 ] && [ "$tbd_syms" = "$exp_syms" ] && [ "$tbd_syms" = "$LIBSYS_EXPORTS " ] || {
	echo "FAIL: tbd($tbd_cnt)/dylib($exp_cnt)/LIBSYS_EXPORTS mismatch"
	exit 5
}
echo "  ok: rebase_size=0 bind_size=0 nm_u=0 exports/tbd/LIBSYS_EXPORTS parity 406/406/406 OK"

mkdir -p "$TM" "$R/usr/lib" "$R/app"
echo "== header check: strings.h double-include and stdlib.h declarations"
cat > "$TM/hdr_check.c" <<'EOF'
#include <strings.h>
#ifndef LS_STRINGS_H
#error "strings.h include guard missing"
#endif
#include <strings.h>
#include <stdlib.h>
void *ls_hdr_check(unsigned int *ctx) {
	(void)aligned_alloc(16, 16);
	(void)valloc(16);
	(void)reallocf(0, 16);
	(void)rand_r(ctx);
	return 0;
}
EOF
clang -arch arm64 -O2 -Wall -Wextra -Werror -ffreestanding -I"$LIBSYS_DIR/libc/include" -c "$TM/hdr_check.c" -o "$TM/hdr_check.o"
echo "  ok: strings.h guard and stdlib.h prototypes clean under -Wall -Wextra -Werror"

if [ ! -x "$PREBUILT_DYLD_DIR/dyld" ]; then
	OUT="$PREBUILT_DYLD_DIR" env -u EXT "$DYLD_DIR/build.sh" > "$TM/dyld.build" 2>&1 || { tail -20 "$TM/dyld.build"; exit 2; }
fi
CF=(-arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
clang "${CF[@]}" -c "$MLDR/macho_map.c" -o "$TM/macho_map.o"
clang "${CF[@]}" -c "$MLDR/gmem.c" -o "$TM/gmem.o"
clang "${CF[@]}" -c "$DYLD_DIR/launch.c" -o "$TM/launch.o"
clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$TM/macho_map.o" "$TM/gmem.o" "$TM/launch.o" -o "$TM/launch"
codesign -s - -f "$TM/launch" 2> /dev/null
cp "$PREBUILT_DYLD_DIR/dyld" "$TM/dyld"
codesign -s - -f "$TM/dyld" 2> /dev/null

clang -arch arm64 -O2 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main \
	-Wl,-no_fixup_chains -L"$MD/tbd" -lSystem -I"$HERE" "$HERE/libsystem_helpers.c" -o "$R/app/helpers"
codesign -s - -f "$R/app/helpers" 2> /dev/null
R="$(cd "$R" && pwd -P)"

EXPECT=(aligned_alloc_ok=1 valloc_ok=1 reallocf_ok=1 rand_r_ok=1)
helpers_ok() {
	rc=0
	: > "$TM/helpers.why"
	rm -f "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
	cp "$1" "$R/usr/lib/libSystem.B.dylib" || return 1
	bound "$TM/launch" --root "$R" "$TM/dyld" "$R/app/helpers" > "$TM/helpers.out" 2> "$TM/helpers.err" || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict"; exit 6; }
	[ "$rc" = 0 ] && want_all "$TM/helpers.out" "${EXPECT[@]}" > "$TM/helpers.why"
}

echo "== -O2 guest run (under dyld + launch)"
helpers_ok "$MD/libSystem.B.dylib" || { echo "FAIL: guest rc=$rc $(cat "$TM/helpers.why" 2>/dev/null) $(head -c 200 "$TM/helpers.err")"; cat "$TM/helpers.out" 2>/dev/null; exit 4; }
echo "  ok: ${#EXPECT[@]} checks passed"

echo "== mutation probes (each must be caught)"
probe_caught() {
	local key="$1"
	! helpers_ok "$MUT" && [ "$rc" -eq 1 ] && grep -qx "${key}=0x0000000000000000" "$TM/helpers.out"
}

mach_mutate hlp_aa_pow2 libsystem_malloc.c 's/ || (alignment & (alignment - 1)) != 0//'
probe_caught 'aligned_alloc_ok' || { echo "FAIL: aligned_alloc non-pow2 bypass not caught"; exit 6; }
echo "  ok: aligned_alloc non-pow2 bypass caught (rc=$rc)"

mach_mutate hlp_aa_mult libsystem_malloc.c 's/ || (size & (alignment - 1)) != 0//'
probe_caught 'aligned_alloc_ok' || { echo "FAIL: aligned_alloc size-multiple bypass not caught"; exit 6; }
echo "  ok: aligned_alloc size-multiple bypass caught (rc=$rc)"

mach_mutate hlp_aa_subptr libsystem_malloc.c '/^void \*aligned_alloc/,/^}/ { s/alignment < sizeof(void \*)/alignment == 0/; s/int err = posix_memalign(&p, alignment, size);/size_t eff = alignment < sizeof(void *) ? sizeof(void *) : alignment; int err = posix_memalign(\&p, eff, size);/; }'
probe_caught 'aligned_alloc_ok' || { echo "FAIL: aligned_alloc sub-pointer acceptance not caught"; exit 6; }
echo "  ok: aligned_alloc sub-pointer acceptance caught (rc=$rc)"

mach_mutate hlp_valloc_align libsystem_malloc.c 's/posix_memalign(&p, vm_page_size, size)/posix_memalign(\&p, 16, size)/'
probe_caught 'valloc_ok' || { echo "FAIL: valloc alignment downgrade not caught"; exit 6; }
echo "  ok: valloc vm_page_size->16 caught (rc=$rc)"

mach_mutate hlp_rf_nofree libsystem_malloc.c '/^void \*reallocf/,/^}/ s/free(p);//'
probe_caught 'reallocf_ok' || { echo "FAIL: reallocf missing free(p) not caught"; exit 6; }
echo "  ok: reallocf missing free(p) caught (rc=$rc)"

mach_mutate hlp_rf_errno libsystem_malloc.c '/^void \*reallocf/,/^}/ s/\*__error() = saved_errno;/*__error() = 0;/'
probe_caught 'reallocf_ok' || { echo "FAIL: reallocf errno clobber not caught"; exit 6; }
echo "  ok: reallocf errno clobber caught (rc=$rc)"

mach_mutate hlp_randr_const libc/glue/glue.c 's/return (int)x;/return 0;/'
probe_caught 'rand_r_ok' || { echo "FAIL: rand_r constant 0 not caught"; exit 6; }
echo "  ok: rand_r constant 0 caught (rc=$rc)"

mach_no_strays
[ "$fail" = 0 ] && echo "libsystem_helpers OK"
