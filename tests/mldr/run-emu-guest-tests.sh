#!/usr/bin/env bash
# Runs the freestanding guest programs through the shim: i386 (as an ELF, and as a Mach-O started by mldr's own loader
# and stack code) and x86_64, with the harnesses that stand in for the rest of mldr (see build-emu-i386-run.sh). Exit 77
# (SKIP) when the host cannot run FEXCore (its page size is not 4 KiB), the shim is not built or a tool is missing: this
# host cannot show anything then.
#
#   tests/mldr/run-emu-guest-tests.sh SHIM.so
set -u
shim=${1:-}
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
skip() { echo "SKIP: $*"; exit 77; }
[ "$(getconf PAGESIZE)" = 4096 ] || skip "the host page size is $(getconf PAGESIZE), FEXCore needs 4096"
[ -f "$shim" ] || skip "no shim (pass the path of libdarling-fexcore.so)"
for tool in clang clang++ ld.lld; do command -v "$tool" > /dev/null || skip "$tool is missing"; done

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"$root/tests/mldr/build-emu-i386-run.sh" "$work/bin" > "$work/build.log" 2>&1 || { cat "$work/build.log"; echo "FAIL: build"; exit 1; }
mkdir "$work/cwd"
cd "$work/cwd" || exit 1
export DARLING_EMU_BACKEND=$shim
failed=0
run() { # NAME EXPECTED_STATUS COMMAND...
	local name=$1 want=$2
	shift 2
	timeout -k 5 120 "$@" > "$work/$name.log" 2>&1
	local status=$?
	if [ $status = "$want" ] && grep -q "all steps ok" "$work/$name.log" && ! grep -q "^FAIL" "$work/$name.log"; then
		echo "PASS: $name"
	else
		cat "$work/$name.log"
		echo "FAIL: $name (exit status $status, expected $want)"
		failed=1
	fi
}
run i386 0 "$work/bin/emu_i386_run" "$work/bin/emu_i386_guest" one two
grep -q "mmap2 fixed at 0xffff0000 -> 0xffff0000" "$work/i386.log" || { echo "FAIL: i386 did not map 0xffff0000"; failed=1; }
run x86_64 5 "$work/bin/emu_x86_64_run" "$work/bin/emu_x86_64_guest" a b
run i386_macho 0 "$work/bin/emu_i386_macho_run" "$work/bin/emu_i386_macho_guest" one two
grep -q "PASS: the commpage signature" "$work/i386_macho.log" || { echo "FAIL: the i386 Mach-O guest did not see the commpage"; failed=1; }
exit $failed
