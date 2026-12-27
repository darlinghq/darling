#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Release -O2 guest test for the 9 Mach APIs in private libSystem.B.dylib (raw and launcher
# fallback modes), plus 36 strict mutation probes. Then mach_msg under signals, compared with the host's libSystem
# (mach_restart_guest.c), and the release of unexpected bootstrap replies (libsystem_bootstrap_reply.c), with 15 more probes.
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
GF=(-O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load)
for g in mach_restart_guest:restart libsystem_bootstrap_reply:reply; do
	clang -arch arm64 "${GF[@]}" -L"$LS_OUT/tbd" -lSystem -I"$HERE" "$HERE/${g%:*}.c" -o "$R/app/${g#*:}" # arch-lint: guest
	codesign -s - -f "$R/app/${g#*:}" 2> /dev/null
done
clang -arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-builtin -I"$HERE" "$HERE/mach_restart_guest.c" -o "$TM/restart_host"
codesign -s - -f "$TM/restart_host" 2> /dev/null
R="$(cd "$R" && pwd -P)"

run_mode() {
	local dylib="$1" mode="$2" tag="$3" app="${4:-mach_ext}"
	rc=0
	cp "$dylib" "$R/usr/lib/libSystem.B.dylib"
	bound env "GUEST_DARLING_MACH_MSG_MODE=$mode" "$TM/machsrv" --allowlist "$MS/allowlist.txt" \
		--run "$TM/launch" --root "$R" "$TM/dyld" "$R/app/$app" > "$TM/$tag.out" 2> "$TM/$tag.err" || rc=$?
}

EXPECT=(vm_ok=1 notify_ok=1 host_sp_ok=1 host_notify_ok=1 mem_entry_ok=1 destroy_ok=1 sem_ok=1 thread_policy_ok=1 vm_map_ok=1 vm_remap_ok=1 self_refs_ok=1 thread_refs_ok=1 ALL_OK=1)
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
echo "  ok: raw mode (12/12 checks)"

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
rm -rf "$fb_src"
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
echo "  ok: fallback mode with MACH_CLASS_KOBJECT=0 (12/12 checks via host ops)"

echo "== mach_msg under signals: the host's libSystem, then ours in both modes"
bound "$TM/restart_host" > "$TM/restart_host.out" || { echo "FAIL: restart host rc=$?" >&2; cat "$TM/restart_host.out" >&2; exit 4; }
same_as_host() { diff <(grep -v '^own_' "$TM/restart_host.out") <(grep -v '^own_' "$1"); }
# the host run must itself show the effect, or equality below would prove nothing
for l in rcv_signals=0x0000000000000005 send_copies=0x0000000000000001 send_intr_kr=0x0000000010000007 \
	rcv_intr_kr=0x0000000010004005 timeout_kr=0x0000000010004003 timeout_signals=0x0000000000000001 rpc_signals=0x0000000000000005 rpc_sent_again=0x0000000000000000 mig_signalled=0x0000000000000001; do
	grep -qxF "$l" "$TM/restart_host.out" || { echo "FAIL: host run lacks $l" >&2; cat "$TM/restart_host.out" >&2; exit 4; }
done
REPLY_EXPECT=()
for k in wrong_id plain two short once receive ool register checkin_send null_name dead_name; do REPLY_EXPECT+=("${k}_kr=5" "${k}_refs=1"); done
REPLY_EXPECT+=(once_released=1 receive_released=1 large_kr=10004004 large_refs=1 checkin_kr=0 checkin_receive_right=1 checkin_refs=1 good_kr=0 good_name=1 good_refs=1 late_kr=0 late_name=1 late_refs=1)
reply_line() { printf '%s=0x%016x' "${1%%=*}" "0x${1#*=}"; }
for mode in raw fallback; do
	run_mode "$LS_OUT/libSystem.B.dylib" "$mode" "restart_$mode" restart
	[ "$rc" = 0 ] && same_as_host "$TM/restart_$mode.out" >&2 ||
		{ echo "FAIL: restart $mode rc=$rc" >&2; cat "$TM/restart_$mode.err" >&2; exit 4; }
	echo "  ok: restart, $mode mode: all $(grep -vc '^own_' "$TM/restart_host.out") compared values as on the host"
	if [ "$mode" = raw ]; then # fallback mode is the host's mach_msg, which loses header rights on a restart
		for k in send send_rcvintr; do
			for l in "own_${k}_q_refs" "own_${k}_r_send_once"; do
				grep -qxF "$l=0x0000000000000001" "$TM/restart_raw.out" ||
					{ echo "FAIL: restart raw: $l is not 1" >&2; cat "$TM/restart_raw.out" >&2; exit 4; }
			done
		done
		echo "  ok: restarted sends made one header right of each kind"
	fi
	run_mode "$LS_OUT/libSystem.B.dylib" "$mode" "reply_$mode" reply
	[ "$rc" = 0 ] || { echo "FAIL: reply $mode rc=$rc" >&2; cat "$TM/reply_$mode.out" "$TM/reply_$mode.err" >&2; exit 4; }
	for kv in "${REPLY_EXPECT[@]}"; do
		grep -qxF "$(reply_line "$kv")" "$TM/reply_$mode.out" ||
			{ echo "FAIL: reply $mode lacks $kv" >&2; cat "$TM/reply_$mode.out" >&2; exit 4; }
	done
	echo "  ok: unexpected bootstrap replies, $mode mode: ${#REPLY_EXPECT[@]} checks"
done
echo "== mutation probes (36 total)"
# build_mutant NAME NEEDLE REPL FILE: the dylib with that one edit, in $mout
build_mutant() {
	local name="$1" needle="$2" repl="$3" file="$4"
	local msrc="$MUT_BASE/${name}_src"
	mout="$MUT_BASE/${name}_out"
	rm -rf "$msrc" "$mout" # an earlier run with the same OUT: cp -R would nest the copy and leave the old source in place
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
	python3 -I - "$msrc/$file" "$needle" "$repl" <<'PY'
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
}
mutate_ls() {
	local name="$1" mode="$2" needle="$3" repl="$4" want="$5" file="${6:-libsystem_mach.c}" mout
	build_mutant "$name" "$needle" "$repl" "$file"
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

mutate_ls task_self_uncached raw 'return mach_task_self_ ? mach_task_self_ : mach_task_self(); }' 'return mach_task_self(); }' 'self_refs_ok=0'
mutate_ls task_self_fn_cached raw 'mach_port_t mach_task_self(void) { return (mach_port_t)MACH_T1(MACH_N_TASK_SELF, 0); }' 'mach_port_t mach_task_self(void) { return mach_task_self_ ? mach_task_self_ : (mach_port_t)MACH_T1(MACH_N_TASK_SELF, 0); }' 'self_refs_ok=0'
mutate_ls bootstrap_self_uncached raw 'mach_port_mod_refs(libsystem_self_port(), rp' 'extern mach_port_t mach_task_self(void); mach_port_mod_refs(mach_task_self(), rp' 'self_refs_ok=0' libsystem_bootstrap.c
mutate_ls srp_self_uncached raw $'	mach_port_t self = libsystem_self_port();\n	switch (rights) {' $'	mach_port_t self = mach_task_self();\n	switch (rights) {' 'self_refs_ok=0'
mutate_ls thread_port_unreleased raw '	if (mp) mach_port_deallocate(libsystem_self_port(), mp);' '	(void)mp;' 'thread_refs_ok=0' libsystem_thread.c

echo "== mutation probes of the two checks above (15 total)"
# mutate_msg NAME APP NEEDLE REPL KEY FILE: the guest must report KEY wrong; a hang (the alarm, 142) is not a catch
mutate_msg() {
	local name="$1" app="$2" needle="$3" repl="$4" key="$5" file="$6" mout good
	build_mutant "$name" "$needle" "$repl" "$file"
	run_mode "$mout/libSystem.B.dylib" raw "mut_$name" "$app"
	good="$(grep "^$key=" "$TM/${app}_raw.out")"
	[ "$rc" != 142 ] && grep -q "^$key=" "$TM/mut_$name.out" && ! grep -qxF "$good" "$TM/mut_$name.out" ||
		{ echo "FAIL: mutation $name was not caught by $key (rc=$rc)" >&2; cat "$TM/mut_$name.out" "$TM/mut_$name.err" >&2; exit 6; }
	echo "  ok: mutation '$name' caught ($key)"
}
mutate_msg send_not_repeated restart 'while (kr == MACH_SEND_INTERRUPTED &&' 'while (0 &&' send_kr mach_msg.h
mutate_msg rcv_not_repeated restart 'while (kr == MACH_RCV_INTERRUPTED &&' 'while (0 &&' rcv_kr mach_msg.h
mutate_msg rcv_repeat_sends restart 'o & ~(mach_u64)MACH_OPT_SEND, 0,' 'o, send_size,' rpc_sent_again mach_msg.h
mutate_msg send_original_header restart 'do kr = mach_msg2_trap(m, o, send_size, rcv_size, rcv_name, timeout);' $'mach_hdr_t first = { 0 };\n\tif (o & MACH_OPT_SEND) first = *(mach_hdr_t *)m;\n\tdo { if (o & MACH_OPT_SEND) *(mach_hdr_t *)m = first; kr = mach_msg2_trap(m, o, send_size, rcv_size, rcv_name, timeout); }' own_send_q_refs mach_msg.h
mutate_msg rcv_repeat_no_timeout restart 'o & ~(mach_u64)MACH_OPT_SEND, 0,' 'o & ~(mach_u64)(MACH_OPT_SEND | MACH_OPT_RCV_TIMEOUT), 0,' timeout_kr mach_msg.h
mutate_msg send_intr_ignored restart ' && !(option & MACH_OPT_SEND_INTERRUPT)' '' send_intr_kr mach_msg.h
mutate_msg rcv_intr_ignored restart ' && !(option & MACH_OPT_RCV_INTERRUPT)' '' rcv_intr_kr mach_msg.h
mutate_msg reply_not_released reply $'	mach_msg_destroy(h);\n' '' wrong_id_refs libsystem_bootstrap.c
# without the type check an array of ports is handed out as a port, and its cut address kills the guest when it is released
build_mutant reply_any_descriptor ' || m[9] >> 24 != PORT_DESCRIPTOR' '' libsystem_bootstrap.c
run_mode "$mout/libSystem.B.dylib" raw mut_reply_any_descriptor reply
[ "$rc" = 139 ] && grep -q '^receive_released=' "$TM/mut_reply_any_descriptor.out" && ! grep -q '^ool_kr=' "$TM/mut_reply_any_descriptor.out" ||
	{ echo "FAIL: mutation reply_any_descriptor: rc=$rc, wanted a crash in the port-array case" >&2; cat "$TM/mut_reply_any_descriptor.out" "$TM/mut_reply_any_descriptor.err" >&2; exit 6; }
echo "  ok: mutation 'reply_any_descriptor' caught (crash in the port-array case)"
mutate_msg reply_any_right reply ' || ((m[9] >> 16) & 0xff) != right' ' || !right' once_kr libsystem_bootstrap.c
mutate_msg reply_checkin_wants_send reply 'id == CHECKIN_ID ? PORT_RECEIVE : PORT_SEND' 'id ? PORT_SEND : PORT_RECEIVE' checkin_kr libsystem_bootstrap.c
mutate_msg reply_null_name reply '!m[7] || ' '' null_name_kr libsystem_bootstrap.c
mutate_msg reply_dead_name reply ' || m[7] == ~0u' '' dead_name_kr libsystem_bootstrap.c
mutate_msg reply_short_wait reply 'TIMEOUT_MS = 10000' 'TIMEOUT_MS = 3000' late_kr libsystem_bootstrap.c
mutate_msg reply_name_released reply $'		m[7] = 0;\n' '' good_refs libsystem_bootstrap.c

echo "libsystem_mach_ext OK"
