#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# A classic (pre-10.6) i386 guest leaves main through the guest libSystem's exit(3): its atexit handler runs. fex-followup makes the start glue call the exit of
# the library that is loaded as /usr/lib/libSystem.B.dylib (found by binder_export); this checks that for an image bound the classic way (no LC_DYLD_INFO, slid library).
# The library is the real one: the objects that src/startup/mldr/macos/libsystem/build.sh makes for i386, linked once more with version 10.4 and -seg1addr.
# Needs: fex_host (FEX_HOST, built from this tree), the cctools-port ld64 (LD64), and what build.sh needs for i386 (MUSL, LD64). arm64 host, no x86_64 program.
# NOT RUN by its author: no fex_host could be built where this was written.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/classic_binder_exit}"
LS="$REPO/src/startup/mldr/macos/libsystem"
PPC_TOOL="${PPC_TOOL:-$REPO/build-macos/toolchain/prefix/bin/powerpc-apple-darwin8}"
LD64="${LD64:-$PPC_TOOL-ld}"
FEX_HOST="${FEX_HOST:?FEX_HOST must name a fex_host built from this tree}"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
[ -x "$LD64" ] && [ -x "$FEX_HOST" ] || { echo "FAIL: missing ld64 ($LD64) or fex_host ($FEX_HOST)"; exit 2; }
fail() { echo "FAIL: $*"; exit 4; }
mkdir -p "$OUT/ls" "$OUT/g"

# 1. the objects of the real i386 libSystem (build.sh also links the 10.6 library, which this test does not use)
LD64="$LD64" bash "$LS/build.sh" "$LS" "$OUT/ls" i386 >"$OUT/build.log" 2>&1 || { tail -20 "$OUT/build.log"; fail "libsystem/build.sh i386"; }
# 2. once more, as a classic library: 10.4, no LC_DYLD_INFO, slid by -seg1addr, the same exports
"$LD64" -arch i386 -dylib -macosx_version_min 10.4 -seg1addr 0x10000 -install_name /usr/lib/libSystem.B.dylib \
	-exported_symbols_list "$OUT/ls/exports.txt" -o "$OUT/g/libSystem_classic.dylib" \
	"$OUT/ls/libsystem_i386.o" "$OUT/ls/libsystem_malloc.o" "$OUT/ls/libsystem_st.o" "$OUT/ls/setjmp_i386.o" $(cat "$OUT/ls/libc/gen/objs.txt")
! otool -l "$OUT/g/libSystem_classic.dylib" | grep -q LC_DYLD_INFO || fail "the classic library must omit LC_DYLD_INFO"

# 3. the guest: atexit(handler) from main, then return 0 (the glue calls exit(0))
cat >"$OUT/g/exit_i386.s" <<'ASM'
.section __TEXT,__jump_table,symbol_stubs,pure_instructions,5
L_at: .indirect_symbol _atexit
	hlt; hlt; hlt; hlt; hlt
L_wr: .indirect_symbol _write
	hlt; hlt; hlt; hlt; hlt
.data
_amsg: .ascii "ATEXIT_RAN\n"
.text
_handler:
	call L2
L2:
	pop %ebx
	lea _amsg-L2(%ebx), %edx
	push $11
	push %edx
	push $1
	call L_wr
	add $12, %esp
	ret
.globl _main
_main:
	call L1
L1:
	pop %ebx
	lea _handler-L1(%ebx), %eax
	push %eax
	call L_at
	add $4, %esp
	xor %eax, %eax
	ret
ASM
printf '.text\n.globl dyld_stub_binding_helper\ndyld_stub_binding_helper:\n  push $71\n  call _exit\n' >"$OUT/g/stub_help.s"
clang -target i386-apple-macos10.4 -c "$OUT/g/stub_help.s" -o "$OUT/g/stub_help.o"
clang -target i386-apple-macos10.4 -c "$OUT/g/exit_i386.s" -o "$OUT/g/exit_i386.o"
"$LD64" -arch i386 -macosx_version_min 10.4 -e _main -bind_at_load -o "$OUT/g/exit_i386" "$OUT/g/exit_i386.o" "$OUT/g/stub_help.o" "$OUT/g/libSystem_classic.dylib"
! otool -l "$OUT/g/exit_i386" | grep -q LC_DYLD_INFO || fail "the guest must omit LC_DYLD_INFO"

# 4. run: the handler's line must come out, and the exit status is 0
# Not through first_window.sh: small programs of our own, no window, on hosts built here with a libSystem of this test. So the guest's home and
# temporary folders are set here: a guest without them uses the real home of the user.
mkdir -p "$OUT/guest-home"
export HOME="$OUT/guest-home" CFFIXED_USER_HOME="$OUT/guest-home" TMPDIR="$OUT/guest-home/"
rc=0; out="$("$FEX_HOST" --mode i386 --libsystem "$OUT/g/libSystem_classic.dylib" "$OUT/g/exit_i386" 2>"$OUT/e")" || rc=$?
[ "$rc" = 0 ] || fail "exit status $rc: $(tail -2 "$OUT/e")"
[ "$out" = "ATEXIT_RAN" ] || fail "atexit handler did not run: got '$out'"
echo "classic_binder_exit OK"
