#!/usr/bin/env bash
# Checks an installed m68k-elf toolchain: assembles a 68020 file of four instructions and compares the raw bytes
# with the encoding written out below. The source is our own.
#
#   smoke.sh [PREFIX]      PREFIX as for build.sh
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
# shellcheck source=versions.env
. "$here/versions.env"
PREFIX=${1:-${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}}
t=$PREFIX/bin/$TARGET

fail() { echo "smoke: $*" >&2; exit 1; }

for tool in as ld objcopy; do
	[[ -x $t-$tool ]] || fail "missing $t-$tool"
done

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# moveq #0,d0 | extb.l d0 (68020 and later) | move.l #$12345678,d1 | rts
cat >"$tmp/t.s" <<'ASM'
	.text
	.globl	_start
_start:
	moveq	#0,%d0
	extb.l	%d0
	move.l	#0x12345678,%d1
	rts
ASM
expected="7000 49c0 223c 1234 5678 4e75"
expected=${expected// /}

hex_of() { # object-or-executable
	"$t-objcopy" -O binary --only-section=.text "$1" "$tmp/out.bin"
	od -An -v -tx1 "$tmp/out.bin" | tr -d ' \n'
}

"$t-as" -m68020 -o "$tmp/t.o" "$tmp/t.s"
got=$(hex_of "$tmp/t.o")
[[ $got == "$expected" ]] || fail "assembled bytes $got, expected $expected"

"$t-ld" -Ttext=0 -e _start -o "$tmp/t.elf" "$tmp/t.o"
got=$(hex_of "$tmp/t.elf")
[[ $got == "$expected" ]] || fail "linked bytes $got, expected $expected"

# extb.l does not exist on the 68000, so the CPU selection must matter: gas must reject it for that reason.
if err=$("$t-as" -m68000 -o "$tmp/t000.o" "$tmp/t.s" 2>&1); then
	fail "extb.l assembled for -m68000"
fi
[[ $err == *"needs 68020"* ]] || fail "-m68000 rejected the file for another reason: $err"

echo "smoke: ok ($expected)"
