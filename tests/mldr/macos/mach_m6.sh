#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Mach M6: guest-side vchroot path remapping via launch --vchroot and private libSystem.B.dylib.
# Runs host unit tests, vchroot + inactive guest checks, CLI negatives, and 10 mutation probes (all in copies under $OUT).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
MLDR="$REPO/src/startup/mldr/macos"
LS="$MLDR/libsystem"
DYLD_DIR="$MLDR/dyld-port"
PREBUILT_DYLD_DIR="${PREBUILT_DYLD_DIR:-${DYLD_OUT:-$REPO/build-macos/dyld/out}}"
OUT="${OUT:-$REPO/build-macos/tests}"
SDK="$(xcrun --show-sdk-path)"
M6="$OUT/mach_m6"; R="$M6/root"; U="$M6/u_root"
rm -rf "$M6"
mkdir -p "$M6/ls" "$R/usr/lib" "$R/app" "$R/sub" "$U"

export MUSL="${MUSL:-$REPO/build-macos/musl}"
bound() { perl -e 'alarm 20; exec @ARGV' -- "$@"; }

echo "== 1. vchroot host unit tests (-O2 -Wall -Wextra -Werror)"
clang -arch arm64 -O2 -Wall -Wextra -Werror -DVCHROOT_HOST_UNIT -I"$LS" \
	"$LS/libsystem_vchroot.c" "$HERE/vchroot_unit.c" -o "$M6/vchroot_unit"
bound "$M6/vchroot_unit" "$U"

echo "== 2. build launch, libSystem.B.dylib, and m6_guest (-O2)"
CF=(-arch arm64 -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
clang "${CF[@]}" -c "$MLDR/macho_map.c" -o "$M6/macho_map.o"
clang "${CF[@]}" -c "$MLDR/gmem.c" -o "$M6/gmem.o"
clang "${CF[@]}" -c "$DYLD_DIR/launch.c" -o "$M6/launch.o"
clang -arch arm64 -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$M6/macho_map.o" "$M6/gmem.o" "$M6/launch.o" -o "$M6/launch"
codesign -s - -f "$M6/launch" 2>/dev/null

if [ ! -x "$PREBUILT_DYLD_DIR/dyld" ]; then
	OUT="$PREBUILT_DYLD_DIR" env -u EXT "$DYLD_DIR/build.sh" >"$M6/dyld.build" 2>&1 || { tail -20 "$M6/dyld.build"; exit 2; }
fi
cp "$PREBUILT_DYLD_DIR/dyld" "$M6/dyld"; codesign -s - -f "$M6/dyld" 2>/dev/null

"$LS/build.sh" "$LS" "$M6/ls" arm64 >"$M6/ls.build" 2>&1 || { cat "$M6/ls.build"; exit 2; }
[ "$(otool -l "$M6/ls/libSystem.B.dylib" | awk '/rebase_size/{print $2}')" = 0 ] ||
	{ echo "FAIL: libSystem.B.dylib gained rebase info"; exit 5; }
[ -z "$(nm -u "$M6/ls/libSystem.B.dylib")" ] || { echo "FAIL: libSystem.B.dylib has undefined symbols"; exit 5; }

mkdir -p "$M6/tbd"
cp "$LS/libSystem.tbd" "$M6/tbd/libSystem.tbd"
clang -arch arm64 -O2 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Wextra -Werror -nostdlib \
	-Wl,-e,_main -Wl,-no_fixup_chains -L"$M6/tbd" -lSystem "$HERE/mach_m6_guest.c" -o "$R/app/m6_guest"
codesign -s - -f "$R/app/m6_guest" 2>/dev/null
[ "$(otool -L "$R/app/m6_guest" | tail -n +2 | wc -l | tr -d ' ')" = 1 ] &&
	otool -L "$R/app/m6_guest" | grep -q '^	/usr/lib/libSystem.B.dylib ' ||
	{ echo "FAIL: m6_guest unexpected deps"; otool -L "$R/app/m6_guest"; exit 5; }

R="$(cd "$R" && pwd -P)"
M6="$(cd "$M6" && pwd -P)"
printf 'vchroot_ok\n' > "$R/sentinel.txt"
printf 'fopen_sentinel\n' > "$R/fopen_ok.txt"
printf 'sub_ok\n' > "$R/sub/in.txt"
printf 'root_esc_ok\n' > "$R/esc_target.txt"
printf 'host_outside\n' > "$M6/outside.txt"
printf 'host_esc_BAD\n' > "$M6/esc_target.txt"
ln -s "sub/in.txt" "$R/link_rel"
ln -s "/sub/in.txt" "$R/link_abs"
ln -s "/sub" "$R/link_dir"
ln -s "/sentinel.txt" "$R/sub/in_link"
ln -s "../esc_target.txt" "$R/link_esc"
ln -s "/no/such/target" "$R/link_dangling"
ln -s "/loop_b" "$R/loop_a"
ln -s "/loop_a" "$R/loop_b"
ln -s "outside.txt" "$M6/off_link"

reset_mut_fixtures() {
	rm -rf "$R/mk_clamp" "$R/mk_renamed" "$R/sub/mk_a" "$R/sub/mk_sym" "$R/sub/mk_sl" "$R/sub/mk_rs" "$R/link_rel_mv" "$R/dev_mv_bad"
	if [ ! -L "$R/link_rel" ]; then ln -s "sub/in.txt" "$R/link_rel"; fi
}

run_vchroot() { # DYLIB OUTPRE
	local dylib="$1" pre="$2" rc=0
	reset_mut_fixtures
	rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$dylib" "$R/usr/lib/libSystem.B.dylib" || return 2
	(cd "$M6" && bound "$M6/launch" --root "$R" --vchroot "$M6/dyld" "$R/app/m6_guest" vchroot) >"$pre.out" 2>"$pre.err" || rc=$?
	[ "$rc" = 0 ] && ! grep -q '=0$' "$pre.out" && [ "$(grep -c '=1$' "$pre.out")" = 57 ]
}

echo "== 3. CLI negatives and vchroot/off guest runs"
rc=0; bound "$M6/launch" --vchroot "$M6/dyld" "$R/app/m6_guest" vchroot >"$M6/neg1.out" 2>"$M6/neg1.err" || rc=$?
[ "$rc" != 0 ] && grep -qF -- "--vchroot requires --root" "$M6/neg1.err" ||
	{ echo "FAIL: --vchroot without --root (rc=$rc): $(cat "$M6/neg1.err")"; exit 4; }
rc=0; GUEST_DARLING_VCHROOT=/tmp bound "$M6/launch" --root "$R" "$M6/dyld" "$R/app/m6_guest" vchroot >"$M6/neg2.out" 2>"$M6/neg2.err" || rc=$?
[ "$rc" != 0 ] && grep -qF -- "vchroot is set only by --vchroot" "$M6/neg2.err" ||
	{ echo "FAIL: GUEST_DARLING_VCHROOT rejected (rc=$rc): $(cat "$M6/neg2.err")"; exit 4; }
echo "  ok: CLI negatives rejected loudly"

run_vchroot "$M6/ls/libSystem.B.dylib" "$M6/t_on" || { echo "FAIL: vchroot mode"; cat "$M6/t_on.out" "$M6/t_on.err"; exit 4; }
echo "  ok: vchroot mode passed all 57 checks (launch started outside root)"

rc=0
rm -rf "$M6/off_d1" "$M6/off_d2"
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$M6/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
(cd "$M6" && bound "$M6/launch" --root "$R" "$M6/dyld" "$R/app/m6_guest" off "$M6" "$M6/outside.txt") >"$M6/t_off.out" 2>"$M6/t_off.err" || rc=$?
[ "$rc" = 0 ] && ! grep -q '=0$' "$M6/t_off.out" && [ "$(grep -c '=1$' "$M6/t_off.out")" = 9 ] ||
	{ echo "FAIL: off mode (rc=$rc)"; cat "$M6/t_off.out" "$M6/t_off.err"; exit 4; }
echo "  ok: inactive (no --vchroot) mode passed all 9 checks"

echo "== 4. mutation probes (each must be caught)"
mut_ls() { # NAME FILE SED -> builds $MDYLIB
	local name="$1" file="$2" expr="$3" d="$M6/lsrc_$1"
	rm -rf "$d"; cp -R "$LS" "$d"
	sed -i '' -e "$expr" "$d/$file"
	cmp -s "$LS/$file" "$d/$file" && { echo "FAIL: mutation $name changed nothing"; exit 6; }
	"$d/build.sh" "$d" "$d/out" arm64 >"$d.build" 2>&1 || { echo "FAIL: mutation $name did not build"; cat "$d.build"; exit 6; }
	MDYLIB="$d/out/libSystem.B.dylib"
}

mut_ls no_vchroot_init libsystem_dyld.c 's/libsystem_vchroot_init(apple);/\/\/ mutated/'
if run_vchroot "$MDYLIB" "$M6/m_noinit"; then echo "FAIL: no_vchroot_init survived"; exit 6; fi
grep -qx 'open_sentinel=0' "$M6/m_noinit.out" && grep -qx 'execpath_unexpanded=0' "$M6/m_noinit.out" ||
	{ echo "FAIL: no_vchroot_init did not trip expected checks"; cat "$M6/m_noinit.out"; exit 6; }
echo "  ok: mutation 'no_vchroot_init' caught (open_sentinel=0, execpath_unexpanded=0)"

mut_ls no_dotdot_clamp libsystem_vchroot.c 's/pop_component(cur, &cur_len); if (!more)/if (cur_len + 3 < sizeof(cur)) { if (cur_len > 1) cur[cur_len++] = 47; cur[cur_len++] = 46; cur[cur_len++] = 46; cur[cur_len] = 0; } if (!more)/'
if run_vchroot "$MDYLIB" "$M6/m_noclamp"; then echo "FAIL: no_dotdot_clamp survived"; exit 6; fi
grep -qx 'dotdot_clamp=0' "$M6/m_noclamp.out" && grep -qx 'link_esc_clamped=0' "$M6/m_noclamp.out" ||
	{ echo "FAIL: no_dotdot_clamp did not trip expected checks"; cat "$M6/m_noclamp.out"; exit 6; }
echo "  ok: mutation 'no_dotdot_clamp' caught (dotdot_clamp=0, link_esc_clamped=0)"

mut_ls no_symlink_follow libsystem_vchroot.c 's/if (more || has_slash || follow_last)/if (0)/'
if run_vchroot "$MDYLIB" "$M6/m_nosym"; then echo "FAIL: no_symlink_follow survived"; exit 6; fi
grep -qx 'link_abs=0' "$M6/m_nosym.out" && grep -qx 'link_esc_clamped=0' "$M6/m_nosym.out" && grep -qx 'stat_follows=0' "$M6/m_nosym.out" ||
	{ echo "FAIL: no_symlink_follow did not trip expected checks"; cat "$M6/m_nosym.out"; exit 6; }
echo "  ok: mutation 'no_symlink_follow' caught (link_abs=0, link_esc_clamped=0, stat_follows=0)"

mut_ls no_unexpand libsystem_vchroot.c 's/if (!g_active || !host || !out || cap < 2 || !v_starts(host, g_root)) return -1;/return -1;/'
if run_vchroot "$MDYLIB" "$M6/m_nounexp"; then echo "FAIL: no_unexpand survived"; exit 6; fi
grep -qx 'getcwd_sub=0' "$M6/m_nounexp.out" && grep -qx 'execpath_unexpanded=0' "$M6/m_nounexp.out" ||
	{ echo "FAIL: no_unexpand did not trip expected checks"; cat "$M6/m_nounexp.out"; exit 6; }
echo "  ok: mutation 'no_unexpand' caught (getcwd_sub=0, execpath_unexpanded=0)"

mut_ls no_eloop libsystem_vchroot.c 's/return V_ELOOP;/return V_EINVAL;/'
if run_vchroot "$MDYLIB" "$M6/m_noeloop"; then echo "FAIL: no_eloop survived"; exit 6; fi
grep -qx 'loop_eloop=0' "$M6/m_noeloop.out" ||
	{ echo "FAIL: no_eloop did not trip loop_eloop"; cat "$M6/m_noeloop.out"; exit 6; }
echo "  ok: mutation 'no_eloop' caught (loop_eloop=0)"

mut_ls no_mkdir_remap libsystem_vchroot.c 's/return vraw_mkdir(p, mode);/return vraw_mkdir(path, mode);/'
if run_vchroot "$MDYLIB" "$M6/m_nomkdir"; then echo "FAIL: no_mkdir_remap survived"; exit 6; fi
grep -qx 'mkdir_inside=0' "$M6/m_nomkdir.out" && grep -qx 'mkdir_dev_null_enoent=0' "$M6/m_nomkdir.out" ||
	{ echo "FAIL: no_mkdir_remap did not trip expected checks"; cat "$M6/m_nomkdir.out"; exit 6; }
echo "  ok: mutation 'no_mkdir_remap' caught (mkdir_inside=0, mkdir_dev_null_enoent=0)"

mut_ls no_rmdir_remap libsystem_vchroot.c 's/return vraw_rmdir(p);/return vraw_rmdir(path);/'
if run_vchroot "$MDYLIB" "$M6/m_normdir"; then echo "FAIL: no_rmdir_remap survived"; exit 6; fi
grep -qx 'rmdir_inside=0' "$M6/m_normdir.out" && grep -qx 'rmdir_dev_null_enoent=0' "$M6/m_normdir.out" ||
	{ echo "FAIL: no_rmdir_remap did not trip expected checks"; cat "$M6/m_normdir.out"; exit 6; }
echo "  ok: mutation 'no_rmdir_remap' caught (rmdir_inside=0, rmdir_dev_null_enoent=0)"

mut_ls no_rmdir_root_guard libsystem_vchroot.c 's/if (g_active && p && v_eq(p, g_root)) return v_err_ret(V_EBUSY);/\/\/ mutated/'
if run_vchroot "$MDYLIB" "$M6/m_normdirroot"; then echo "FAIL: no_rmdir_root_guard survived"; exit 6; fi
grep -qx 'rmdir_root_ebusy=0' "$M6/m_normdirroot.out" && grep -qx 'rmdir_dotdot_root_ebusy=0' "$M6/m_normdirroot.out" && grep -qx 'rmdir_clamp_root_ebusy=0' "$M6/m_normdirroot.out" ||
	{ echo "FAIL: no_rmdir_root_guard did not trip expected checks"; cat "$M6/m_normdirroot.out"; exit 6; }
echo "  ok: mutation 'no_rmdir_root_guard' caught (rmdir_root_ebusy=0, rmdir_dotdot_root_ebusy=0, rmdir_clamp_root_ebusy=0)"

mut_ls rename_alias_buf libsystem_vchroot.c 's/remap_or_self(newpath, 0, 0, V_AT_FDCWD, nbuf, &np)/remap_or_self(newpath, 0, 0, V_AT_FDCWD, obuf, \&np)/'
if run_vchroot "$MDYLIB" "$M6/m_renalias"; then echo "FAIL: rename_alias_buf survived"; exit 6; fi
grep -qx 'rename_cross_dir=0' "$M6/m_renalias.out" && grep -qx 'rename_nofollow=0' "$M6/m_renalias.out" ||
	{ echo "FAIL: rename_alias_buf did not trip expected checks"; cat "$M6/m_renalias.out"; exit 6; }
echo "  ok: mutation 'rename_alias_buf' caught (rename_cross_dir=0, rename_nofollow=0)"

mut_ls no_readlink_remap libsystem_vchroot.c 's/return vraw_readlink(p, buf, bufsiz);/return vraw_readlink(path, buf, bufsiz);/'
if run_vchroot "$MDYLIB" "$M6/m_noreadlink"; then echo "FAIL: no_readlink_remap survived"; exit 6; fi
grep -qx 'readlink_rel_raw=0' "$M6/m_noreadlink.out" && grep -qx 'readlink_abs_raw=0' "$M6/m_noreadlink.out" && grep -qx 'readlink_esc_raw=0' "$M6/m_noreadlink.out" ||
	{ echo "FAIL: no_readlink_remap did not trip expected checks"; cat "$M6/m_noreadlink.out"; exit 6; }
echo "  ok: mutation 'no_readlink_remap' caught (readlink_rel_raw=0, readlink_abs_raw=0, readlink_esc_raw=0)"

reset_mut_fixtures
rm -rf "$M6"/lsrc_*
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$M6/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
echo "mach_m6 OK"
