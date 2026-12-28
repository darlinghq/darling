#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# -O2 guest under dyld + launch for the libc functions objc4's clients need beyond the C library: directories and readlink and time, setlocale, sscanf, memset_pattern16. The `pub.` lines must equal the same program's on the host libSystem
# (on HOST_ARCH; the arm64 host also smoke-runs an x86_64 build under Rosetta 2). Every run is bounded.
. "$(dirname "$0")/mach_common.sh"
GUEST_ARCH=(-arch arm64) # arch-lint: guest
DYLD_DIR="$MLDR/dyld-port"
PREBUILT_DYLD_DIR="${PREBUILT_DYLD_DIR:-${DYLD_OUT:-$REPO/build-macos/dyld/out}}"
TM="$OUT/libsystem/libcfn_rt"
R="$TM/root"
cleanup() {
	if [ -n "${OUT:-}" ]; then
		rm -rf "$OUT/libsystem"/msrc_lf_* "$OUT/libsystem"/mm_lf_* "$OUT/libsystem"/musl_lf_*
	fi
}
trap cleanup EXIT
mach_build

rm -rf "$TM/tree"
mkdir -p "$TM" "$R/usr/lib" "$R/app" "$TM/tree/small/sub" "$TM/tree/big"
: > "$TM/tree/small/a"; : > "$TM/tree/small/b"; : > "$TM/tree/small/c"; ln -s a_target "$TM/tree/small/lnk"
for i in $(seq 1 300); do : > "$TM/tree/big/file_$i"; done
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
TREE="$(cd "$TM/tree" && pwd -P)"

echo "== host probe ($HOST_ARCH)"
clang -arch "$HOST_ARCH" -O1 -Wall -Werror -DHOST "$HERE/libsystem_libcfn.c" -o "$TM/libcfn_host"
bound "$TM/libcfn_host" "D:$TREE" > "$TM/host.out" || { echo "FAIL: host probe rc=$?"; cat "$TM/host.out"; exit 4; }
if arch -x86_64 /usr/bin/true 2> /dev/null; then # smoke: the same probe as x86_64 under Rosetta 2
	clang -arch x86_64 -O1 -Wall -Werror -DHOST "$HERE/libsystem_libcfn.c" -o "$TM/libcfn_host_x86"
	bound arch -x86_64 "$TM/libcfn_host_x86" "D:$TREE" > "$TM/host_x86.out" || { echo "FAIL: x86_64 host probe rc=$?"; exit 4; }
	diff <(grep '^pub\.' "$TM/host.out" | grep -v '^pub.time') <(grep '^pub\.' "$TM/host_x86.out" | grep -v '^pub.time') > /dev/null \
		|| { echo "FAIL: x86_64 host probe differs from arm64"; exit 4; }
	echo "  ok: x86_64 probe under Rosetta identical"
fi

clang "${GUEST_ARCH[@]}" -O1 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main \
	-Wl,-no_fixup_chains -L"$MD/tbd" -lSystem -I"$LIBSYS_DIR/libc/include" "$HERE/libsystem_libcfn.c" -o "$R/app/libcfn"
codesign -s - -f "$R/app/libcfn" 2> /dev/null
R="$(cd "$R" && pwd -P)"

# the divergences from the host that known-issues.md records: the guest's value is pinned here, and the host's must differ from it
DIV_PINS='div.setlocale_c_utf8=(null)
div.scan_0x_hex=0,-1,-1
div.scan_1e=0,-1,-1
div.scan_1e_plus_x=0,-1,-1
div.scan_width4_float=0,-1,-1
div.scan_llong_overflow=1,-9223372036854775808,19
div.scan_5c_short=0,abc,-1'

# guest_ok DYLIB: clean exit, the public lines equal the host's, and each recorded divergence is still exactly as pinned
guest_ok() {
	rc=0
	rm -f "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
	cp "$1" "$R/usr/lib/libSystem.B.dylib" || return 1
	perl -e 'alarm shift; exec @ARGV' -- 30 "$TM/launch" --root "$R" "$TM/dyld" "$R/app/libcfn" "D:$TREE" > "$TM/guest.out" 2> "$TM/guest.err" || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict"; exit 6; }
	[ "$rc" = 0 ] && diff <(grep '^pub\.' "$TM/host.out") <(grep '^pub\.' "$TM/guest.out") > "$TM/diff.out" || return 1
	grep '^div\.' "$TM/guest.out" > "$TM/div.guest"; grep '^div\.' "$TM/host.out" > "$TM/div.host"
	[ "$(wc -l < "$TM/div.guest" | tr -d ' ')" = 7 ] || { echo "divergence lines missing" > "$TM/diff.out"; return 1; }
	diff <(printf '%s\n' "$DIV_PINS") "$TM/div.guest" > "$TM/diff.out" || return 1
	! diff "$TM/div.host" "$TM/div.guest" > /dev/null || { echo "a pinned divergence no longer differs from the host" > "$TM/diff.out"; return 1; }
}

# cxx_ok INCLUDE_DIR: a C++ caller of opendir, readdir and closedir links against the unmangled names
cxx_ok() {
	cat > "$TM/dirent_cxx.cpp" <<'CXX'
#include <dirent.h>
int main(int, char **argv)
{
	DIR *d = opendir(argv[0]);
	struct dirent *e = d ? readdir(d) : 0;
	return d ? closedir(d) + (e ? 0 : 0) : 1;
}
CXX
	clang++ "${GUEST_ARCH[@]}" -O1 -fno-exceptions -fno-rtti -nostdlib -nostdinc++ -I"$1" -Wl,-e,_main -Wl,-no_fixup_chains \
		-L"$MD/tbd" -lSystem "$TM/dirent_cxx.cpp" -o "$TM/dirent_cxx" 2> "$TM/cxx.err" || return 1
	local u; u="$(nm -u "$TM/dirent_cxx")"
	for f in _opendir _readdir _closedir; do printf '%s\n' "$u" | grep -qx "$f" || return 1; done
	! printf '%s\n' "$u" | grep -q '_Z'
}

echo "== guest vs host (differential)"
guest_ok "$MD/libSystem.B.dylib" || { echo "FAIL: guest rc=$rc"; cat "$TM/diff.out"; head -c 300 "$TM/guest.err"; exit 4; }
echo "  ok: $(grep -c '^pub\.' "$TM/host.out") public lines identical"

echo "== opendir under a vchroot (a path resolves inside the root, never to the host)"
mkdir -p "$R/vt" "$TM/outside_dir"; : > "$R/vt/a"; : > "$R/vt/b"; : > "$R/vt/c"; : > "$TM/outside_dir/x"
# vchroot_ok DYLIB: the guest sees its own /vt, cannot open a host path outside the root, and /.. is /
vchroot_ok() {
	rc=0
	rm -f "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
	cp "$1" "$R/usr/lib/libSystem.B.dylib" || return 1
	perl -e 'alarm shift; exec @ARGV' -- 30 "$TM/launch" --root "$R" --vchroot "$TM/dyld" "$R/app/libcfn" "V:$TM/outside_dir" > "$TM/vc.out" 2> "$TM/vc.err" || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict"; exit 6; }
	[ "$rc" = 0 ] && printf 'vc.inside=3\nvc.outside=1,2\nvc.dotdot=1\n' | diff - "$TM/vc.out" > "$TM/diff.out"
}
vchroot_ok "$MD/libSystem.B.dylib" || { echo "FAIL: vchroot opendir rc=$rc"; cat "$TM/diff.out"; head -c 300 "$TM/vc.err"; exit 4; }
echo "  ok: inside 3 entries, outside refused with ENOENT, /.. is /"

echo "== C++ callers see unmangled opendir, readdir, closedir"
cxx_ok "$LIBSYS_DIR/libc/include" || { echo "FAIL: C++ link of dirent.h"; head -5 "$TM/cxx.err"; exit 4; }
echo "  ok: links, nm -u lists _opendir _readdir _closedir and no mangled name"

echo "== mutation probes (each must be caught)"
probe() { # NAME FILE SED
	mach_mutate "lf_$1" "$2" "$3"
	! guest_ok "$MUT" || { echo "FAIL: mutation $1 not caught"; exit 6; }
	echo "  ok: $1 caught (rc=$rc)"
}
# a header without the extern "C" wrapper must fail the C++ check
cp -R "$LIBSYS_DIR/libc/include" "$OUT/libsystem/msrc_lf_inc"
sed -i '' 's/#ifdef __cplusplus/#if 0/' "$OUT/libsystem/msrc_lf_inc/dirent.h"
! cxx_ok "$OUT/libsystem/msrc_lf_inc" || { echo "FAIL: mutation dirent_no_extern_c not caught"; exit 6; }
echo "  ok: dirent_no_extern_c caught"
probe readdir_eof_clears_errno libc/glue/dirent.c 's/if (n == 0) return 0;/if (n == 0) { errno = 0; return 0; }/'
probe opendir_no_cloexec libc/glue/dirent.c 's/O_RDONLY | O_DIRECTORY | O_CLOEXEC/O_RDONLY | O_DIRECTORY/'
probe setlocale_category_8 libc/glue/misc.c 's/category > 6/category > 7/'
probe readdir_skips_dirs libc/glue/dirent.c 's/if (d->cur.d_ino == 0) continue;/if (d->cur.d_ino == 0 || d->cur.d_name[0] == 0) continue; d->off += 0; if (d->cur.d_type == 4) continue;/'
probe readdir_one_buffer libc/glue/dirent.c 's/if (n == 0) return 0;/if (n == 0 || d->pos > 0) return 0;/'
probe readdir_namlen libc/glue/dirent.c 's/memcpy(d->cur.d_name, p + 21, d->cur.d_namlen);/memcpy(d->cur.d_name, p + 21, d->cur.d_namlen - 1);/'
probe opendir_no_directory_flag libc/glue/dirent.c 's/O_RDONLY | O_DIRECTORY | O_CLOEXEC/O_RDONLY | O_CLOEXEC/'
probe closedir_keeps_fd libc/glue/dirent.c 's/return close(fd);/return 0;/'
probe time_ignores_pointer libc/glue/misc.c 's/if (t) \*t = tv.tv_sec;//'
probe setlocale_accepts_any libc/glue/misc.c 's/else return 0;/else posix_name = 1;/'
probe setlocale_posix_as_c libc/glue/misc.c 's/return (char \*)(posix_name ? "POSIX" : "C");/return (char *)"C";/'
probe pattern_restarts libc/glue/misc.c 's/p\[i \& 15\]/p[i % 15]/'
probe pattern_over_len libc/glue/misc.c 's/i < len; i++) d\[i\]/i <= len; i++) d[i]/'
# musl_probe NAME FILE SED: the same on a copy of the fetched musl tree (build.sh takes it through MUSL and MUSL_UNPINNED)
musl_probe() {
	local name="lf_$1" tree="$OUT/libsystem/musl_lf_$1" src="$OUT/libsystem/msrc_lf_$1"
	rm -rf "$tree" "$src"; mkdir -p "$tree"
	(cd "$MUSL" && tar cf - --exclude=.git .) | tar xf - -C "$tree"
	sed -i '' -e "$3" "$tree/$2"
	cmp -s "$MUSL/$2" "$tree/$2" && { echo "FAIL: probe $1 changed nothing"; exit 6; }
	cp -R "$LIBSYS_DIR" "$src"; mkdir -p "$OUT/libsystem/mm_$name"
	MUSL="$tree" MUSL_UNPINNED=1 "$src/build.sh" "$src" "$OUT/libsystem/mm_$name" > "$OUT/libsystem/mm_$name.build" 2>&1 || { echo "FAIL: probe $1 did not build"; tail -3 "$OUT/libsystem/mm_$name.build"; exit 6; }
	! guest_ok "$OUT/libsystem/mm_$name/libSystem.B.dylib" || { echo "FAIL: mutation $1 not caught"; rm -rf "$tree"; exit 6; }
	echo "  ok: $1 caught (rc=$rc)"; rm -rf "$tree"
}
musl_probe scan_octal_as_decimal src/stdio/vfscanf.c '/case .o.:/{n;s/base = 8;/base = 10;/;}'
musl_probe scan_width_ignored src/stdio/vfscanf.c 's/width = 10\*width + \*p - .0.;/width = width;/'
probe readlink_wrong_call libsystem.s 's/^STUB readlink, 58/STUB readlink, 20/'
mach_mutate lf_vchroot_bypass libc/shim/syscall_arch.h 's/if (n == 5)/if (n == 4)/'
! vchroot_ok "$MUT" || { echo "FAIL: mutation vchroot_bypass not caught"; exit 6; }
echo "  ok: vchroot_bypass caught (rc=$rc)"

mach_no_strays
[ "$fail" = 0 ] && echo "libsystem_libcfn OK"
