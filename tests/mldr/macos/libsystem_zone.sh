#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Differential test: the same malloc zone matrix runs as a host probe against the live macOS libSystem and as a
# -O2 guest under dyld + launch against the private libSystem; the outputs must be identical. Mutation probes must each break it.
. "$(dirname "$0")/mach_common.sh"
DYLD_DIR="$MLDR/dyld-port"
PREBUILT_DYLD_DIR="${PREBUILT_DYLD_DIR:-${DYLD_OUT:-$REPO/build-macos/dyld/out}}"
TM="$OUT/libsystem/zone_rt"
R="$TM/root"
cleanup() {
	if [ -n "${OUT:-}" ]; then
		rm -rf "$OUT/libsystem"/msrc_zone_* "$OUT/libsystem"/mm_zone_*
	fi
}
trap cleanup EXIT
mach_build

mkdir -p "$TM" "$R/usr/lib" "$R/app"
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

echo "== host probe"
clang -O2 -Wall -Werror -I"$HERE" "$HERE/libsystem_zone_host.c" -o "$TM/zone_host"
bound "$TM/zone_host" > "$TM/host.out" || { echo "FAIL: host probe rc=$?"; exit 4; }
clang -O2 -Wall -Werror -DZC_FIRST -I"$HERE" "$HERE/libsystem_zone_host.c" -o "$TM/zone_host_first"
bound "$TM/zone_host_first" > "$TM/host_first.out" || { echo "FAIL: host first probe rc=$?"; exit 4; }

clang -arch arm64 -O2 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main \
	-Wl,-no_fixup_chains -L"$MD/tbd" -lSystem -I"$HERE" -isystem "$LIBSYS_DIR/libc/include" "$HERE/libsystem_zone_guest.c" -o "$R/app/zone"
codesign -s - -f "$R/app/zone" 2> /dev/null
clang -arch arm64 -O2 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main -DZC_FIRST \
	-Wl,-no_fixup_chains -L"$MD/tbd" -lSystem -I"$HERE" -isystem "$LIBSYS_DIR/libc/include" "$HERE/libsystem_zone_guest.c" -o "$R/app/zone_first"
codesign -s - -f "$R/app/zone_first" 2> /dev/null
R="$(cd "$R" && pwd -P)"

# zone_diff DYLIB [APP]: guest output must equal the host's and be long enough to mean something; the diff is left in $TM/diff.out
zone_diff() {
	rc=0
	local app="${2:-zone}" ref="$TM/host.out" min=100
	[ "$app" = zone ] || { ref="$TM/host_first.out"; min=0; }
	rm -f "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
	cp "$1" "$R/usr/lib/libSystem.B.dylib" || return 1
	bound "$TM/launch" --root "$R" ${VCH:+--vchroot} "$TM/dyld" "$R/app/$app" > "$TM/guest.out" 2> "$TM/guest.err" || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict"; exit 6; }
	[ "$rc" = 0 ] && [ "$(wc -l < "$ref")" -gt "$min" ] && diff "$ref" "$TM/guest.out" > "$TM/diff.out"
}

echo "== guest vs host (differential)"
zone_diff "$MD/libSystem.B.dylib" || { echo "FAIL: guest rc=$rc differs from host"; cat "$TM/diff.out"; head -c 300 "$TM/guest.err"; exit 4; }
echo "  ok: $(wc -l < "$TM/host.out" | tr -d ' ') lines identical"
zone_diff "$MD/libSystem.B.dylib" zone_first || { echo "FAIL: first-use guest rc=$rc differs from host"; cat "$TM/diff.out"; exit 4; }
echo "  ok: first-use case identical"
# the same under launch --vchroot: libSystem's access() is then the path remapper, which reads the pointer itself; malloc_size and from_ptr must not use it
VCH=1 zone_diff "$MD/libSystem.B.dylib" || { echo "FAIL: guest under --vchroot rc=$rc differs from host"; cat "$TM/diff.out"; head -c 300 "$TM/guest.err"; exit 4; }
echo "  ok: identical under --vchroot (wild pointers: page zero, after PROT_NONE, after unmapped, unterminated)"
echo "== mutation probes (each must break the differential)"
probe() { # NAME FILE SED [APP]
	mach_mutate "zone_$1" "$2" "$3"
	! zone_diff "$MUT" "${4:-zone}" || { echo "FAIL: mutation $1 not caught"; exit 6; }
	echo "  ok: $1 caught (rc=$rc)"
}
# back to the remapping access(): the wild pointers fault in the remapper under --vchroot, which only the second differential sees
VCH=1 probe vchroot_access libsystem_malloc.c 's/extern int vraw_access(const char \*, int);/extern int access(const char *, int);/;s/#define probe_access vraw_access/#define probe_access access/'
probe from_ptr_aligned libsystem_malloc.c 's/return st == ST_USED || st == ST_BIG || st == ST_ALIGNED;/return st == ST_USED || st == ST_BIG;/'
probe from_ptr_free libsystem_malloc.c 's/return st == ST_USED || st == ST_BIG || st == ST_ALIGNED;/return st != 0 \&\& st != ST_ALIGNED + 1;/'
probe zone_dispatch libsystem_malloc.c 's/^void \*malloc_zone_malloc(zone_t \*z, size_t n) { return n > ZONE_MAX_REQ ? 0 : z->malloc(z, n); }/void *malloc_zone_malloc(zone_t *z, size_t n) { return malloc(n); }/'
probe good_size_round libsystem_malloc.c 's/(n + 0x3fff) . ~(size_t)0x3fff;$/(n + 0x1fff) \& ~(size_t)0x1fff;/'
probe default_name libsystem_malloc.c 's/"DefaultMallocZone"/"DefaultMallocZon"/'
probe batch_count libsystem_malloc.c 's/while (got < want .. (out\[got\] = malloc(n))) got++;/while (got + 1 < want \&\& (out[got] = malloc(n))) got++;/'
probe from_ptr_efault libsystem_malloc.c 's/\*__error() == 14;/*__error() == 15;/'
probe from_ptr_errno libsystem_malloc.c 's/\&\& \*__error() == 14;/\&\& *__error() == 14; saved_errno = 0;/'
# the real window is a few stores; the delay loop widens it on purpose so the 16-thread first-use case catches it every run
probe dzone_publish_first libsystem_malloc.c 's/default_zone.size = zone_size;/__atomic_store_n(\&default_zone.version, 10, __ATOMIC_RELEASE); for (volatile int i_ = 0; i_ < 3000000; i_++) {} default_zone.size = zone_size;/'
probe batch_null_slot libsystem_malloc.c 's/return z->batch_malloc ? z->batch_malloc(z, n, out, want) : 0;/return z->batch_malloc(z, n, out, want);/'
probe malloc_size_unchecked libsystem_malloc.c 's/size_t n = owned_locked(p) ? blk_size(p) : 0;\n\tlibsystem_unlock/X/;/^size_t malloc_size(/,/^}/ s/owned_locked(p) ? blk_size(p) : 0/blk_size(p)/'
probe from_ptr_misaligned libsystem_malloc.c 's/if (a < sizeof(struct blk) || (a . 15)) return 0;/if (a < sizeof(struct blk)) return 0;/'
probe memalign_null_slot libsystem_malloc.c 's/z->version >= 5 .. z->memalign ? /z->version >= 5 ? /'
probe memalign_old_version libsystem_malloc.c 's/z->version >= 5 .. z->memalign ? /z->memalign ? /'
# header read under the lock: without it a concurrent free of a mapped block unmaps the header between the check and the read
probe from_ptr_nolock libsystem_malloc.c '/^static int owned(const void \*p)/,/^}/ s/libsystem_lock(&heap_lock);//'
probe size_nolock libsystem_malloc.c '/^static size_t zone_size(/,/^}/ s/libsystem_lock(&heap_lock);//'
probe from_ptr_nodzone libsystem_malloc.c 's/return owned(p) ? dzone() : 0;/return owned(p) ? \&default_zone : 0;/' zone_first
probe valloc_slot libsystem_malloc.c 's/{ (void)z; return valloc(n); }/{ (void)z; return malloc(n); }/'
probe memalign_v5 libsystem_malloc.c 's/z->version >= 5 \&\& z->memalign ? /z->version > 5 \&\& z->memalign ? /'
probe memalign_min_check libsystem_malloc.c 's/if (a < sizeof(void \*) || (a & (a - 1))) return 0;/if (a \& (a - 1)) return 0;/'
probe memalign_pow2_check libsystem_malloc.c 's/if (a < sizeof(void \*) || (a & (a - 1))) return 0;/if (a < sizeof(void *)) return 0;/'
probe malloc_max_check libsystem_malloc.c 's/return n > ZONE_MAX_REQ ? 0 : z->malloc(z, n);/return z->malloc(z, n);/'
probe realloc_max_check libsystem_malloc.c 's/return n > ZONE_MAX_REQ ? 0 : z->realloc(z, p, n);/return z->realloc(z, p, n);/'
probe max_boundary libsystem_malloc.c 's/#define ZONE_MAX_REQ ((size_t)-1 - 0x8000)/#define ZONE_MAX_REQ ((size_t)-1 - 0x7fff)/'
probe realloc_max_errno libsystem_malloc.c 's/return n > ZONE_MAX_REQ ? 0 : z->realloc/return n > ZONE_MAX_REQ ? (*__error() = 12, 0) : z->realloc/'

mach_no_strays
[ "$fail" = 0 ] && echo "libsystem_zone OK"
