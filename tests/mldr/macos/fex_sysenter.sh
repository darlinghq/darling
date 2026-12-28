#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# i386 sysenter (0F 34) test suite: runs the 6 sysenter guests + x86_64 #UD check,
# plus 3 fast fex_host.cpp mutation probes proving ecx args, edx return, and ret_eip preservation all bite.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
MLDR="$REPO/src/startup/mldr/macos"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
OUT="${OUT:-$REPO/build-macos/tests}"
SB="$OUT/fex_sysenter"
mkdir -p "$SB/guests"

BUILD_ONLY=1 OUT="$FEX_OUT" "$FEX_DIR/run.sh"
B="$FEX_OUT/build"
HOST="$FEX_OUT/fex_host"
FLAGS="$(ninja -C "$B" -t commands FEXCore | grep 'Interface/Core/Core.cpp$' | sed -e 's|^[^ ]* ||' -e 's| -MD .*||' || true)"
[ -n "$FLAGS" ] || { echo "FAIL: cannot read FEXCore compile flags from $B"; exit 2; }
LIBS="$(find "$B" -name '*.a' ! -name 'libJemallocLibs.a' | sort | tr '\n' ' ')"

for m in sysenter sysenter_esp_clobber sysenter_err sysenter_lseek sysenter_stack_hole sysenter_stack_wild; do
	python3 -I "$FEX_DIR/mkguest.py" "$SB/guests/i_$m.bin" --mode "$m" --format i386
done
python3 -I "$FEX_DIR/mkguest.py" "$SB/guests/x_sysenter_ud.bin" --mode sysenter_ud --format flat

run_guest() { # BIN MODE GUEST OUT_PREFIX
	local bin="$1" mode="$2" guest="$3" pfx="$4" rc=0
	perl -e 'alarm 20; exec @ARGV' "$bin" --mode "$mode" "$guest" >"$pfx.out" 2>"$pfx.err" || rc=$?
	echo "$rc"
}

rc="$(run_guest "$HOST" i386 "$SB/guests/i_sysenter.bin" "$SB/i_sysenter")"
{ [ "$rc" = 0 ] && printf 'hello i386\n' | cmp -s - "$SB/i_sysenter.out" && grep -q "guest_syscalls=2$" "$SB/i_sysenter.err"; } || { echo "FAIL: i_sysenter rc=$rc"; exit 4; }
rc="$(run_guest "$HOST" i386 "$SB/guests/i_sysenter_esp_clobber.bin" "$SB/i_sysenter_esp_clobber")"
{ [ "$rc" = 0 ] && printf 'hello i386\n' | cmp -s - "$SB/i_sysenter_esp_clobber.out" && grep -q "guest_syscalls=2$" "$SB/i_sysenter_esp_clobber.err"; } || { echo "FAIL: i_sysenter_esp_clobber rc=$rc"; exit 4; }
rc="$(run_guest "$HOST" i386 "$SB/guests/i_sysenter_err.bin" "$SB/i_sysenter_err")"
[ "$rc" = 9 ] || { echo "FAIL: i_sysenter_err rc=$rc"; exit 4; }
rc="$(run_guest "$HOST" i386 "$SB/guests/i_sysenter_lseek.bin" "$SB/i_sysenter_lseek")"
{ [ "$rc" = 0 ] && printf 'hello i386\n' | cmp -s - "$SB/i_sysenter_lseek.out"; } || { echo "FAIL: i_sysenter_lseek rc=$rc"; exit 4; }
rc="$(run_guest "$HOST" i386 "$SB/guests/i_sysenter_stack_hole.bin" "$SB/i_sysenter_stack_hole")"
{ [ "$rc" = 14 ] && [ ! -s "$SB/i_sysenter_stack_hole.out" ]; } || { echo "FAIL: i_sysenter_stack_hole rc=$rc"; exit 4; }
rc="$(run_guest "$HOST" i386 "$SB/guests/i_sysenter_stack_wild.bin" "$SB/i_sysenter_stack_wild")"
{ [ "$rc" = 70 ] && [ ! -s "$SB/i_sysenter_stack_wild.out" ] && grep -q "^fex_host: .*guest address range 0x100000000+0x4 is outside the guest window" "$SB/i_sysenter_stack_wild.err"; } || { echo "FAIL: i_sysenter_stack_wild rc=$rc"; exit 4; }
rc="$(run_guest "$HOST" x86_64 "$SB/guests/x_sysenter_ud.bin" "$SB/x_sysenter_ud")"
{ [ "$rc" = 70 ] && [ ! -s "$SB/x_sysenter_ud.out" ] && grep -q "^fex_host: .*guest exception: trap 6 signal 4" "$SB/x_sysenter_ud.err"; } || { echo "FAIL: x_sysenter_ud rc=$rc"; exit 4; }
echo "  ok: 6/6 i386 sysenter guests passed and x86_64 sysenter raised #UD"

mut_probe() { # NAME PY_SUB GUEST WANT_CHECK
	local name="$1" py="$2" guest="$3" want="$4" src="$SB/fex_host_$1.cpp" bin="$SB/fex_host_$1" rc=0
	cp "$FEX_DIR/fex_host.cpp" "$src"
	python3 -c "$py" "$src"
	cmp -s "$FEX_DIR/fex_host.cpp" "$src" && { echo "FAIL: mutation $name changed nothing"; exit 6; }
	# shellcheck disable=SC2086
	eval c++ "$FLAGS" -I'"$FEX_DIR"' -I'"$MLDR"' -Wno-unused-parameter -fno-color-diagnostics \
		-o '"$bin"' '"$src"' '"$FEX_OUT/macho_map.o"' '"$FEX_OUT/gmem.o"' \
		'"$FEX_OUT/binder.o"' '"$FEX_OUT/guest_sys.o"' '"$FEX_OUT/winalloc.o"' $LIBS 2>"$bin.log" || { cat "$bin.log"; exit 6; }
	codesign -s - -f "$bin" 2>/dev/null
	rc="$(run_guest "$bin" i386 "$SB/guests/$guest.bin" "$SB/m_$name")"
	case "$want" in
		esp_fault) { [ "$rc" = 70 ] && [ ! -s "$SB/m_$name.out" ] && grep -q "^fex_host: .*guest 0x30000c (inside the guest window)" "$SB/m_$name.err"; } || { echo "FAIL: mutation $name did not fault on clobbered esp (rc=$rc): $(tail -2 "$SB/m_$name.err")"; exit 6; } ;;
		ud2) { [ "$rc" = 70 ] && printf 'hello i386\n' | cmp -s - "$SB/m_$name.out" && grep -q "^fex_host: .*guest exception: trap 6 signal 4" "$SB/m_$name.err"; } || { echo "FAIL: mutation $name did not hit ud2 (rc=$rc): $(tail -2 "$SB/m_$name.err")"; exit 6; } ;;
		lseek_rip1) { [ "$rc" = 70 ] && printf 'hello i386\n' | cmp -s - "$SB/m_$name.out" && grep -Eq "^fex_host: .*guest exception: trap 14 signal 11 si_code [0-9]+ at guest rip 0x1 " "$SB/m_$name.err"; } || { echo "FAIL: mutation $name did not jump to rip=1 after lseek (rc=$rc): $(tail -2 "$SB/m_$name.err")"; exit 6; } ;;
	esac
	echo "  ok: mutation '$name' caught as expected (rc=$rc)"
}

mut_probe use_esp_not_ecx \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("is_sysenter ? FEXCore::X86State::REG_RCX : FEXCore::X86State::REG_RSP", "FEXCore::X86State::REG_RSP", 1); assert s1!=s; p.write_text(s1)' \
	i_sysenter_esp_clobber esp_fault

mut_probe step_rip_not_edx \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("s.rip = ret_eip;", "s.rip += 2;", 1); assert s1!=s; p.write_text(s1)' \
	i_sysenter ud2

mut_probe clobber_ret_eip_with_rdx \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("const uint32_t ret_eip = is_sysenter ? static_cast<uint32_t>(s.gregs[FEXCore::X86State::REG_RDX]) : 0;", "uint32_t ret_eip = 0;", 1); assert s1!=s; s2=s1.replace("if (is_sysenter) {\n      s.rip = ret_eip;", "if (is_sysenter) {\n      ret_eip = static_cast<uint32_t>(s.gregs[FEXCore::X86State::REG_RDX]);\n      s.rip = ret_eip;", 1); assert s2!=s1; p.write_text(s2)' \
	i_sysenter_lseek lseek_rip1

echo "fex_sysenter OK"
