#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# -O2 guest under dyld + launch for the libm of the private libSystem (musl's, plus __exp10 and a clean-room __sincos_stret), compared
# value by value with the same program on the host's libSystem (on HOST_ARCH; the arm64 host also smoke-runs an x86_64
# build under Rosetta 2). Bounds per function are in libsystem_libm_cmp.py: bit-exact for fmod and modf, 2 ULP for the rest.
. "$(dirname "$0")/mach_common.sh"
GUEST_ARCH=(-arch arm64) # arch-lint: guest
DYLD_DIR="$MLDR/dyld-port"
PREBUILT_DYLD_DIR="${PREBUILT_DYLD_DIR:-${DYLD_OUT:-$REPO/build-macos/dyld/out}}"
TM="$OUT/libsystem/libm_rt"
R="$TM/root"
cleanup() {
	if [ -n "${OUT:-}" ]; then
		rm -rf "$OUT/libsystem"/msrc_lm_* "$OUT/libsystem"/mm_lm_* "$OUT/libsystem/musl_lm_"*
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

echo "== host probe ($HOST_ARCH)"
clang -arch "$HOST_ARCH" -O0 -fno-builtin -Wno-everything -DHOST "$HERE/libsystem_libm.c" -o "$TM/libm_host"
bound "$TM/libm_host" > "$TM/host.out" || { echo "FAIL: host probe rc=$?"; exit 4; }
if arch -x86_64 /usr/bin/true 2> /dev/null; then # smoke: the same probe as x86_64 under Rosetta 2
	clang -arch x86_64 -O0 -fno-builtin -Wno-everything -DHOST "$HERE/libsystem_libm.c" -o "$TM/libm_host_x86"
	bound arch -x86_64 "$TM/libm_host_x86" > "$TM/host_x86.out" || { echo "FAIL: x86_64 host probe rc=$?"; exit 4; }
	python3 -I "$HERE/libsystem_libm_cmp.py" "$TM/host.out" "$TM/host_x86.out" > "$TM/cmp_x86.out" || { echo "FAIL: x86_64 host probe differs"; head -20 "$TM/cmp_x86.out"; exit 4; }
	echo "  ok: x86_64 probe under Rosetta within the same bounds ($(cat "$TM/cmp_x86.out"))"
fi

clang "${GUEST_ARCH[@]}" -O0 -fno-stack-protector -ffreestanding -fno-builtin -Wno-everything -nostdlib -Wl,-e,_main \
	-Wl,-no_fixup_chains -L"$MD/tbd" -lSystem -I"$LIBSYS_DIR/libc/include" "$HERE/libsystem_libm.c" -o "$R/app/libm"
codesign -s - -f "$R/app/libm" 2> /dev/null
R="$(cd "$R" && pwd -P)"

# guest_ok DYLIB: clean exit and every row within its bound of the host's
guest_ok() {
	rc=0
	rm -f "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
	cp "$1" "$R/usr/lib/libSystem.B.dylib" || return 1
	perl -e 'alarm shift; exec @ARGV' -- 30 "$TM/launch" --root "$R" "$TM/dyld" "$R/app/libm" > "$TM/guest.out" 2> "$TM/guest.err" || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict"; exit 6; }
	[ "$rc" = 0 ] && python3 -I "$HERE/libsystem_libm_cmp.py" "$TM/host.out" "$TM/guest.out" > "$TM/cmp.out"
}

echo "== guest vs host (value table)"
guest_ok "$MD/libSystem.B.dylib" || { echo "FAIL: guest rc=$rc"; head -20 "$TM/cmp.out"; head -c 300 "$TM/guest.err"; exit 4; }
echo "  ok: $(wc -l < "$TM/host.out" | tr -d ' ') rows; $(cat "$TM/cmp.out")"

echo "== mutation probes (each must be caught)"
probe() { # NAME FILE SED
	mach_mutate "lm_$1" "$2" "$3"
	! guest_ok "$MUT" || { echo "FAIL: mutation $1 not caught"; exit 6; }
	echo "  ok: $1 caught (rc=$rc)"
}
# musl_probe NAME FILE SED: the same on a copy of the fetched musl tree (build.sh takes it through MUSL and MUSL_UNPINNED)
musl_probe() {
	local name="lm_$1" tree="$OUT/libsystem/musl_lm_$1"
	rm -rf "$tree"; mkdir -p "$tree"
	(cd "$MUSL_TREE" && tar cf - --exclude=.git .) | tar xf - -C "$tree"
	sed -i '' -e "$3" "$tree/$2"
	cmp -s "$MUSL_TREE/$2" "$tree/$2" && { echo "FAIL: probe $1 changed nothing"; exit 6; }
	local src="$OUT/libsystem/msrc_$name"; rm -rf "$src"; cp -R "$LIBSYS_DIR" "$src"
	mkdir -p "$OUT/libsystem/mm_$name"
	MUSL="$tree" MUSL_UNPINNED=1 "$src/build.sh" "$src" "$OUT/libsystem/mm_$name" > "$OUT/libsystem/mm_$name.build" 2>&1 || { echo "FAIL: probe $1 did not build"; tail -3 "$OUT/libsystem/mm_$name.build"; exit 6; }
	! guest_ok "$OUT/libsystem/mm_$name/libSystem.B.dylib" || { echo "FAIL: mutation $1 not caught"; exit 6; }
	echo "  ok: $1 caught (rc=$rc)"
}
MUSL_TREE="${MUSL:-$REPO/build-macos/musl}"
probe sincos_swapped libc/glue/math.c 's/{ sin(x), cos(x) }/{ cos(x), sin(x) }/'
probe exp10_wrong_base libc/glue/math.c 's/return pow(10.0, x);/return pow(10.0, x * 0.5);/'
probe exp10_overflow_clamped libc/glue/math.c 's/return pow(10.0, x);/return pow(10.0, x > 300.0 ? 300.0 : x);/'
musl_probe tanhf_half src/math/tanhf.c 's/expm1f(2\*x)/expm1f(x)/'
musl_probe modf_whole src/math/modf.c 's/u.i \&= ~mask;/u.i \&= ~(mask << 1);/'
musl_probe fmod_sign src/math/fmod.c 's/int sx = ux.i>>63;/int sx = 0;/'

mach_no_strays
[ "$fail" = 0 ] && echo "libsystem_libm OK"
