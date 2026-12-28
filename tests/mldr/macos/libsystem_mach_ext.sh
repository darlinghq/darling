#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Release -O2 guest test for the 9 Mach APIs in private libSystem.B.dylib (raw and launcher
# fallback modes), plus 31 strict mutation probes.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
MLDR="$REPO/src/startup/mldr/macos"
LIBSYS_DIR="$MLDR/libsystem"
DYLD_DIR="$MLDR/dyld-port"
MS="$MLDR/machsrv"
OUT="${OUT:-$REPO/build-macos/libsystem-mach-ext}"
MUSL="${MUSL:-$REPO/build-macos/musl}"
PREBUILT_DYLD_DIR="${PREBUILT_DYLD_DIR:-$REPO/build-macos/dyld/out}"
SDK="$(xcrun --sdk macosx --show-sdk-path)"
SDK="${SDK%/}"

. "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
require_host_arch arm64 "arm64-native guests run in-process (co-residence path)"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd -P)"
LS_OUT="$OUT/ls"
TM="$OUT/rt"
R="$TM/root"
MUT_BASE="$OUT/mut"
mkdir -p "$LS_OUT" "$TM" "$R/usr/lib" "$R/app" "$MUT_BASE"

cleanup() {
	if [ -n "${OUT:-}" ] && [ -d "$MUT_BASE" ]; then
		rm -rf "$MUT_BASE"
	fi
}
trap cleanup EXIT

bound() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }

echo "== build private libSystem.B.dylib, dyld, launch, machsrv"
MUSL="$MUSL" "$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$LS_OUT" > "$OUT/ls.build" 2>&1 || { cat "$OUT/ls.build" >&2; exit 2; }
[ -z "$(nm -u "$LS_OUT/libSystem.B.dylib")" ] || { echo "FAIL: undef symbols in libSystem.B.dylib" >&2; exit 5; }
rb_bad="$(otool -l "$LS_OUT/libSystem.B.dylib" | awk '$1 == "rebase_size" || $1 == "bind_size" { if ($2 != 0) print }')"
[ -z "$rb_bad" ] || { echo "FAIL: non-zero rebase/bind size: $rb_bad" >&2; exit 5; }
mkdir -p "$LS_OUT/tbd"
cp "$LIBSYS_DIR/libSystem.tbd" "$LS_OUT/tbd/libSystem.tbd"

if [ ! -x "$PREBUILT_DYLD_DIR/dyld" ]; then
	OUT="$PREBUILT_DYLD_DIR" env -u EXT "$DYLD_DIR/build.sh" > "$TM/dyld.build" 2>&1 || { tail -20 "$TM/dyld.build" >&2; exit 2; }
fi
CF=(-arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
clang "${CF[@]}" -c "$MLDR/macho_map.c" -o "$TM/macho_map.o"
clang "${CF[@]}" -c "$MLDR/gmem.c" -o "$TM/gmem.o"
clang "${CF[@]}" -c "$DYLD_DIR/launch.c" -o "$TM/launch.o"
clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$TM/macho_map.o" "$TM/gmem.o" "$TM/launch.o" -o "$TM/launch"
clang -arch "$HOST_ARCH" -O2 -Wall -Werror -I"$MS" "$MS/machsrv_main.c" "$MS/machsrv.c" "$MS/xpc_lookup.c" "$MS/xpc_dict.c" "$MS/proxy.c" -o "$TM/machsrv"
cp "$PREBUILT_DYLD_DIR/dyld" "$TM/dyld"
codesign -s - -f "$TM/launch" "$TM/machsrv" "$TM/dyld" 2> /dev/null

clang -arch arm64 -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin \
	-nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load \
	-L"$LS_OUT/tbd" -lSystem "$HERE/libsystem_mach_ext.c" -o "$R/app/mach_ext"
codesign -s - -f "$R/app/mach_ext" 2> /dev/null
R="$(cd "$R" && pwd -P)"

run_mode() {
	local dylib="$1" mode="$2" tag="$3"
	rc=0
	rm -f "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
	cp "$dylib" "$R/usr/lib/libSystem.B.dylib"
	bound env "GUEST_DARLING_MACH_MSG_MODE=$mode" "$TM/machsrv" --allowlist "$MS/allowlist.txt" \
		--run "$TM/launch" --root "$R" "$TM/dyld" "$R/app/mach_ext" > "$TM/$tag.out" 2> "$TM/$tag.err" || rc=$?
}

EXPECT=(vm_ok=1 notify_ok=1 host_sp_ok=1 host_notify_ok=1 mem_entry_ok=1 destroy_ok=1 sem_ok=1 thread_policy_ok=1 vm_map_ok=1 vm_remap_ok=1 ALL_OK=1)
check_all() {
	local f="$1"
	local kv
	for kv in "${EXPECT[@]}"; do
		grep -qxF "$kv" "$f" || return 1
	done
}

echo "== raw mode"
run_mode "$LS_OUT/libSystem.B.dylib" raw raw_ok
[ "$rc" = 0 ] && check_all "$TM/raw_ok.out" || { echo "FAIL: raw rc=$rc" >&2; cat "$TM/raw_ok.out" "$TM/raw_ok.err" >&2; exit 4; }
echo "  ok: raw mode (10/10 checks)"

echo "== a launcher table that fails to parse stops the guest (exit 70, never a silent fallback)"
sed 's/g_mach_ops.version = DARLING_MACH_HOST_OPS_VER;/g_mach_ops.version = DARLING_MACH_HOST_OPS_VER + 1;/' "$DYLD_DIR/launch.c" > "$TM/launch_badver.c"
cmp -s "$TM/launch_badver.c" "$DYLD_DIR/launch.c" && { echo "FAIL: launch_badver changed nothing" >&2; exit 6; }
clang "${CF[@]}" -I"$DYLD_DIR" -c "$TM/launch_badver.c" -o "$TM/launch_badver.o"
clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$TM/macho_map.o" "$TM/gmem.o" "$TM/launch_badver.o" -o "$TM/launch_badver"
codesign -s - -f "$TM/launch_badver" 2> /dev/null
rc=0
bound env "GUEST_DARLING_MACH_MSG_MODE=auto" "$TM/machsrv" --allowlist "$MS/allowlist.txt" \
	--run "$TM/launch_badver" --root "$R" "$TM/dyld" "$R/app/mach_ext" > "$TM/badver.out" 2> "$TM/badver.err" || rc=$?
[ "$rc" = 70 ] && grep -q 'darling_mach_ops from launcher is invalid or a different version' "$TM/badver.out" "$TM/badver.err" ||
	{ echo "FAIL: a version-mismatched launcher table gave rc=$rc without the message" >&2; cat "$TM/badver.out" "$TM/badver.err" >&2; exit 4; }
echo "  ok: version-mismatched launcher table: rc=70 with the message"

echo "== fallback mode with broken raw trap class (proves kobject MIG calls use g_host_ops)"
fb_src="$MUT_BASE/fb_kcls_src"
fb_out="$MUT_BASE/fb_kcls_out"
mkdir -p "$fb_out"
cp -R "$LIBSYS_DIR" "$fb_src"
python3 -I - "$fb_src/mach_msg.h" <<'PY'
import pathlib, sys
p = pathlib.Path(sys.argv[1])
needle = "#define MACH_CLASS_KOBJECT 0x200000000UL"
repl = "#define MACH_CLASS_KOBJECT 0UL"
text = p.read_text(encoding="utf-8")
if text.count(needle) != 1:
    sys.exit("FAIL: MACH_CLASS_KOBJECT anchor mismatch")
p.write_text(text.replace(needle, repl, 1), encoding="utf-8")
PY
MUSL="$MUSL" "$fb_src/build.sh" "$fb_src" "$fb_out" > "$MUT_BASE/fb_kcls.build" 2>&1 || { cat "$MUT_BASE/fb_kcls.build" >&2; exit 2; }
run_mode "$fb_out/libSystem.B.dylib" fallback fb_ok
[ "$rc" = 0 ] && check_all "$TM/fb_ok.out" || { echo "FAIL: fallback (kcls=0) rc=$rc" >&2; cat "$TM/fb_ok.out" "$TM/fb_ok.err" >&2; exit 4; }
echo "  ok: fallback mode with MACH_CLASS_KOBJECT=0 (10/10 checks via host ops)"

echo "== mutation probes (31 total)"
mutate_ls() {
	local name="$1" mode="$2" needle="$3" repl="$4" want="$5"
	local msrc="$MUT_BASE/${name}_src" mout="$MUT_BASE/${name}_out"
	mkdir -p "$mout"
	cp -R "$LIBSYS_DIR" "$msrc"
	if [ "$name" = "kobj_no_fallback" ] || [ "$name" = "thread_policy_no_fallback" ] || [ "$name" = "vm_map_no_fallback" ] || [ "$name" = "vm_remap_no_fallback" ] || [[ "$name" == *_fb ]]; then
		python3 -I - "$msrc/mach_msg.h" <<'PY'
import pathlib, sys
p = pathlib.Path(sys.argv[1])
needle = "#define MACH_CLASS_KOBJECT 0x200000000UL"
repl = "#define MACH_CLASS_KOBJECT 0UL"
text = p.read_text(encoding="utf-8")
if text.count(needle) != 1:
    sys.exit(f"FAIL: MACH_CLASS_KOBJECT anchor matched {text.count(needle)} times in {p}")
p.write_text(text.replace(needle, repl, 1), encoding="utf-8")
PY
	fi
	python3 -I - "$msrc/libsystem_mach.c" "$needle" "$repl" <<'PY'
import pathlib, sys
p = pathlib.Path(sys.argv[1])
needle, repl = sys.argv[2], sys.argv[3]
text = p.read_text(encoding="utf-8")
cnt = text.count(needle)
if cnt != 1:
    sys.exit(f"FAIL: anchor matched {cnt} times (expected 1) in {p}")
p.write_text(text.replace(needle, repl, 1), encoding="utf-8")
PY
	MUSL="$MUSL" "$msrc/build.sh" "$msrc" "$mout" > "$MUT_BASE/${name}.build" 2>&1 || {
		echo "FAIL: mutation $name failed to build" >&2; tail -20 "$MUT_BASE/${name}.build" >&2; exit 6;
	}
	run_mode "$mout/libSystem.B.dylib" "$mode" "mut_$name"
	if [ "$rc" -eq 0 ] || grep -qxF "ALL_OK=1" "$TM/mut_$name.out"; then
		echo "FAIL: mutation $name was not caught (rc=$rc)" >&2
		cat "$TM/mut_$name.out" "$TM/mut_$name.err" >&2
		exit 6
	fi
	if [ "$want" != "SIGKILL" ]; then
		if ! grep -qxF "$want" "$TM/mut_$name.out"; then
			echo "FAIL: mutation $name lacked marker '$want' (rc=$rc)" >&2
			cat "$TM/mut_$name.out" "$TM/mut_$name.err" >&2
			exit 6
		fi
	elif [ "$rc" -ne 137 ]; then
		echo "FAIL: mutation $name expected rc=137 (got $rc)" >&2
		cat "$TM/mut_$name.out" "$TM/mut_$name.err" >&2
		exit 6
	fi
	if [ "$want" = SIGKILL ]; then
		# a kill is only a verdict if the unmutated library, with the same broken raw trap class, passes in the same mode: that rules out a
		# code-signature or loader kill and shows the kill comes from the mutated call
		local killed_rc="$rc" ctl="$MUT_BASE/ctl_fb"
		if [ ! -s "$ctl/out/libSystem.B.dylib" ]; then
			mkdir -p "$ctl/out"; cp -R "$LIBSYS_DIR/." "$ctl/src"
			sed -i '' 's/#define MACH_CLASS_KOBJECT 0x200000000UL/#define MACH_CLASS_KOBJECT 0UL/' "$ctl/src/mach_msg.h"
			MUSL="$MUSL" "$ctl/src/build.sh" "$ctl/src" "$ctl/out" > "$ctl/build" 2>&1 || { echo "FAIL: control library did not build" >&2; tail -5 "$ctl/build" >&2; exit 6; }
		fi
		run_mode "$ctl/out/libSystem.B.dylib" "$mode" "live_$name"
		if [ "$rc" != 0 ] || ! check_all "$TM/live_$name.out"; then
			echo "FAIL: mutation $name: the kill (rc=$killed_rc) is not specific to the mutated call, the unmutated library gave rc=$rc" >&2
			cat "$TM/live_$name.out" "$TM/live_$name.err" >&2
			exit 6
		fi
		rc="$killed_rc"
	fi
	echo "  ok: mutation '$name' caught (rc=$rc, matched '$want')"
}

mutate_ls mach_msg_destroy_noop raw '	if (!msg || msg->size < sizeof(mach_hdr_t)) return;' '	(void)msg; return;' 'destroy_ok=0'
mutate_ls kobj_no_fallback fallback '	if (g_use_fallback && g_host_ops)
		return g_host_ops->mach_port_request_notification_fn(task, name, msgid, sync, notify, notify_poly, previous);' '	if (0 && g_use_fallback && g_host_ops)
		return g_host_ops->mach_port_request_notification_fn(task, name, msgid, sync, notify, notify_poly, previous);' 'SIGKILL'
mutate_ls port_req_notify_bad_id raw '	MIG_PORT_REQ_NOTIFY = 3213,' '	MIG_PORT_REQ_NOTIFY = 3212,' 'notify_ok=0'
mutate_ls host_req_notify_bad_id raw '	MIG_HOST_REQ_NOTIFY = 217,' '	MIG_HOST_REQ_NOTIFY = 216,' 'host_notify_ok=0'
mutate_ls mem_entry_bad_perm raw '	m.body[10] = (mach_u32)permission;' '	m.body[10] = 1u; (void)permission;' 'mem_entry_ok=0'
mutate_ls destroy_clobber_local raw '	/* msg->local is the receiver'\''s own receive port, not a transferred right. */' '	destroy_port_right(self, msg->local, (bits & MACH_BITS_LOCAL_MASK) >> 8);' 'destroy_ok=0'
mutate_ls guarded_srdelta_neg1 raw '					mach_port_destruct(self, name, 0, guard);' '					mach_port_destruct(self, name, -1, guard);' 'destroy_ok=0'
mutate_ls host_sp_bad_id raw 'MIG_HOST_GET_SPECIAL = 412,' 'MIG_HOST_GET_SPECIAL = 411,' 'host_sp_ok=0'

mutate_ls thread_policy_no_fallback fallback '	if (g_use_fallback && g_host_ops)
		return g_host_ops->thread_policy_fn(thread, policy, base, count, 1);' '	if (0 && g_use_fallback && g_host_ops)
		return g_host_ops->thread_policy_fn(thread, policy, base, count, 1);' 'SIGKILL'

mutate_ls vm_map_bad_id raw '	MIG_VM_MAP = 4811,' '	MIG_VM_MAP = 4810,' 'vm_map_ok=0'
mutate_ls vm_map_bad_disp raw '	m.body[3] = (mach_u32)MACH_DISP_COPY_SEND << 16;
	m.body[4] = 0; m.body[5] = 1;
	m.body[6] = (mach_u32)(*address & 0xffffffffu);' '	m.body[3] = (mach_u32)MACH_DISP_MOVE_SEND << 16;
	m.body[4] = 0; m.body[5] = 1;
	m.body[6] = (mach_u32)(*address & 0xffffffffu);' 'vm_map_ok=0'
mutate_ls vm_map_field_swap raw '	m.body[15] = (mach_u32)copy;
	m.body[16] = (mach_u32)cur;
	m.body[17] = (mach_u32)max;
	m.body[18] = (mach_u32)inheritance;' '	m.body[15] = (mach_u32)inheritance;
	m.body[16] = (mach_u32)cur;
	m.body[17] = (mach_u32)max;
	m.body[18] = (mach_u32)copy;' 'vm_map_ok=0'
mutate_ls vm_map_no_fallback fallback '	if (g_use_fallback && g_host_ops) {
		uint64_t a = *address;' '	if (0 && g_use_fallback && g_host_ops) {
		uint64_t a = *address;' 'SIGKILL'
mutate_ls vm_remap_bad_id raw ' MIG_VM_REMAP = 4813,' ' MIG_VM_REMAP = 4812,' 'vm_remap_ok=0'
mutate_ls vm_remap_bad_disp raw '	m.body[1] = src_task;
	m.body[2] = 0;
	m.body[3] = (mach_u32)MACH_DISP_COPY_SEND << 16;' '	m.body[1] = src_task;
	m.body[2] = 0;
	m.body[3] = (mach_u32)MACH_DISP_MAKE_ONCE << 16;' 'vm_remap_ok=0'
mutate_ls vm_remap_field_swap raw '	m.body[15] = (mach_u32)copy;
	m.body[16] = (mach_u32)inheritance;' '	m.body[15] = (mach_u32)inheritance;
	m.body[16] = (mach_u32)copy;' 'vm_remap_ok=0'
mutate_ls vm_remap_no_fallback fallback '	if (g_use_fallback && g_host_ops) {
		uint64_t a = *target_address;' '	if (0 && g_use_fallback && g_host_ops) {
		uint64_t a = *target_address;' 'SIGKILL'

mutate_ls vm_map_offset_dropped raw '	m.body[13] = (mach_u32)(offset & 0xffffffffu); m.body[14] = (mach_u32)(offset >> 32);' '	m.body[13] = 0; m.body[14] = 0;' 'vm_map_ok=0'
mutate_ls vm_map_size_trunc raw '	m.body[8] = (mach_u32)(size & 0xffffffffu); m.body[9] = (mach_u32)(size >> 32);
	m.body[10] = (mach_u32)(mask & 0xffffffffu); m.body[11] = (mach_u32)(mask >> 32);
	m.body[12] = (mach_u32)flags;
	m.body[13] = (mach_u32)(offset' '	m.body[8] = (mach_u32)(size & 0xffffffffu); m.body[9] = 0;
	m.body[10] = (mach_u32)(mask & 0xffffffffu); m.body[11] = (mach_u32)(mask >> 32);
	m.body[12] = (mach_u32)flags;
	m.body[13] = (mach_u32)(offset' 'vm_map_ok=0'
mutate_ls vm_map_mask_zeroed raw '	m.body[10] = (mach_u32)(mask & 0xffffffffu); m.body[11] = (mach_u32)(mask >> 32);
	m.body[12] = (mach_u32)flags;
	m.body[13] = (mach_u32)(offset' '	m.body[10] = 0; m.body[11] = 0;
	m.body[12] = (mach_u32)flags;
	m.body[13] = (mach_u32)(offset' 'vm_map_ok=0'
mutate_ls vm_map_flags_anywhere raw '	m.body[12] = (mach_u32)flags;
	m.body[13] = (mach_u32)(offset' '	m.body[12] = 1u;
	m.body[13] = (mach_u32)(offset' 'vm_map_ok=0'
mutate_ls vm_remap_mask_zeroed raw '	m.body[10] = (mach_u32)(mask & 0xffffffffu); m.body[11] = (mach_u32)(mask >> 32);
	m.body[12] = (mach_u32)flags;
	m.body[13] = (mach_u32)(src_address' '	m.body[10] = 0; m.body[11] = 0;
	m.body[12] = (mach_u32)flags;
	m.body[13] = (mach_u32)(src_address' 'vm_remap_ok=0'
mutate_ls vm_remap_size_trunc raw '	m.body[8] = (mach_u32)(size & 0xffffffffu); m.body[9] = (mach_u32)(size >> 32);
	m.body[10] = (mach_u32)(mask & 0xffffffffu); m.body[11] = (mach_u32)(mask >> 32);
	m.body[12] = (mach_u32)flags;
	m.body[13] = (mach_u32)(src_address' '	m.body[8] = (mach_u32)(size & 0xffffffffu); m.body[9] = 0;
	m.body[10] = (mach_u32)(mask & 0xffffffffu); m.body[11] = (mach_u32)(mask >> 32);
	m.body[12] = (mach_u32)flags;
	m.body[13] = (mach_u32)(src_address' 'vm_remap_ok=0'
mutate_ls vm_remap_flags_anywhere raw '	m.body[12] = (mach_u32)flags;
	m.body[13] = (mach_u32)(src_address' '	m.body[12] = 1u;
	m.body[13] = (mach_u32)(src_address' 'vm_remap_ok=0'

mutate_ls vm_map_offset_dropped_fb fallback 'mach_vm_map_fn(target, &a, size, mask, flags, object, offset, copy, cur, max, inheritance)' 'mach_vm_map_fn(target, &a, size, mask, flags, object, 0, copy, cur, max, inheritance)' 'vm_map_ok=0'
mutate_ls vm_map_size_trunc_fb fallback 'mach_vm_map_fn(target, &a, size, mask, flags, object, offset, copy, cur, max, inheritance)' 'mach_vm_map_fn(target, &a, (uint32_t)size, mask, flags, object, offset, copy, cur, max, inheritance)' 'vm_map_ok=0'
mutate_ls vm_map_mask_zeroed_fb fallback 'mach_vm_map_fn(target, &a, size, mask, flags, object, offset, copy, cur, max, inheritance)' 'mach_vm_map_fn(target, &a, size, 0, flags, object, offset, copy, cur, max, inheritance)' 'vm_map_ok=0'
mutate_ls vm_map_flags_anywhere_fb fallback 'mach_vm_map_fn(target, &a, size, mask, flags, object, offset, copy, cur, max, inheritance)' 'mach_vm_map_fn(target, &a, size, mask, 1, object, offset, copy, cur, max, inheritance)' 'vm_map_ok=0'
mutate_ls vm_remap_mask_zeroed_fb fallback 'mach_vm_remap_fn(target, &a, size, mask, flags, src_task, src_address, copy, &c, &x, inheritance)' 'mach_vm_remap_fn(target, &a, size, 0, flags, src_task, src_address, copy, &c, &x, inheritance)' 'vm_remap_ok=0'
mutate_ls vm_remap_size_trunc_fb fallback 'mach_vm_remap_fn(target, &a, size, mask, flags, src_task, src_address, copy, &c, &x, inheritance)' 'mach_vm_remap_fn(target, &a, (uint32_t)size, mask, flags, src_task, src_address, copy, &c, &x, inheritance)' 'vm_remap_ok=0'
mutate_ls vm_remap_flags_anywhere_fb fallback 'mach_vm_remap_fn(target, &a, size, mask, flags, src_task, src_address, copy, &c, &x, inheritance)' 'mach_vm_remap_fn(target, &a, size, mask, 1, src_task, src_address, copy, &c, &x, inheritance)' 'vm_remap_ok=0'

echo "libsystem_mach_ext OK"
