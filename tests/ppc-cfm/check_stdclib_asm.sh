#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The words of cfm_stdclib.c against cfm_setjmp.s assembled by llvm-mc, and the entry points the C code assumes.
# Usage: check_stdclib_asm.sh <check_stdclib> <cfm_setjmp.s>; exit 77 (skipped) when there is no llvm-mc. A skip means
# the words went unchecked: CI that has llvm-mc must not skip.
set -eu
checker=$1
source=$2
mc=${LLVM_MC:-llvm-mc}
objcopy=${LLVM_OBJCOPY:-llvm-objcopy}
nm=${LLVM_NM:-llvm-nm}
if ! command -v "$mc" >/dev/null 2>&1 || ! command -v "$objcopy" >/dev/null 2>&1 || ! command -v "$nm" >/dev/null 2>&1; then
	echo "SKIP: no llvm-mc, llvm-objcopy and llvm-nm"
	exit 77
fi
dir=$(mktemp -d "${TMPDIR:-/tmp}/p1-asm.XXXXXX")
trap 'rm -rf "$dir"' EXIT
"$mc" -triple=powerpc-unknown-linux-gnu -filetype=obj "$source" -o "$dir/s.o"
"$objcopy" -O binary -j .text "$dir/s.o" "$dir/s.bin"
od -An -v -tx1 "$dir/s.bin" | tr -s ' \n' '\n' | awk 'NF { buf = buf $0; if (++n == 4) { print buf; buf = ""; n = 0 } } END { if (n) print buf }' > "$dir/want"
"$checker" --dump > "$dir/have"
if ! diff "$dir/want" "$dir/have" > "$dir/diff"; then
	echo "FAIL: the words of cfm_stdclib.c differ from the assembly of cfm_setjmp.s:"
	head -20 "$dir/diff"
	exit 1
fi
"$nm" "$dir/s.o" | grep -E ' (T|t) cfm_(setjmp|longjmp|table)$' | sort > "$dir/syms"
cat > "$dir/expect" <<'EOT'
00000000 T cfm_setjmp
000000d8 T cfm_longjmp
0000017c T cfm_table
EOT
if ! diff "$dir/expect" "$dir/syms"; then
	echo "FAIL: entry points moved: LONGJMP_WORD is 54 and TABLE_WORD 95 in cfm_stdclib.c"
	exit 1
fi
# the table geometry in the .s (.set SLOTS, .set SLOT) is the one the C code maps
want_consts=$(sed -n 's/^[[:space:]]*\.set SLOTS, \([0-9]*\)$/SLOTS=\1/p;s/^[[:space:]]*\.set SLOT, \([0-9]*\)$/SLOT=\1/p' "$source" | tr '\n' ' ' | sed 's/ $//')
if [ "$want_consts" != "$("$checker" --constants)" ]; then
	echo "FAIL: the .set constants of $source ($want_consts) differ from cfm_stdclib.h ($("$checker" --constants))"
	exit 1
fi
echo "PASS: $(wc -l < "$dir/want") words equal, entry points at 0, 216 and 380"
