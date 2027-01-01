#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Classic (pre-10.6) Mach-O relocation & indirect-pointer binder tests for ppc BE and i386 LE (no lldb).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/classic_binder}"
MLDR="${MLDR_DIR:-$REPO/src/startup/mldr/macos}"
PPC_TOOL="${PPC_TOOL:-$REPO/build-macos/toolchain/prefix/bin/powerpc-apple-darwin8}"
LD64="${LD64:-$PPC_TOOL-ld}"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
CORES="${CORES:-interpreter cached jit}"
MP="$HERE/ppcguest"; MI="$HERE/i386guest"; LS="$REPO/src/startup/mldr/macos/libsystem"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
[ -x "$LD64" ] && [ -x "$PPC_TOOL-gcc" ] || { echo "FAIL: missing cctools-port toolchain at $PPC_TOOL"; exit 2; }
mkdir -p "$OUT/g" "$OUT/lib" "$OUT/ppc" "$OUT/fex"
fail() { echo "FAIL: $*"; exit 4; }

PPC_HOST="${PPC_HOST:-$OUT/ppc/build/ppcg_host}"
if [ -z "${SKIP_BUILD:-}" ] && { [ ! -x "$PPC_HOST" ] || [ -n "${MLDR_DIR:-}" ]; }; then
	env BUILD_ONLY=1 OUT="$OUT/ppc" PPC_EXTRA_TARGETS=ppcg_host PPCG_MLDR_DIR="$MLDR" \
		${DOLPHIN_PPC_SRC:+DOLPHIN_PPC_SRC="$DOLPHIN_PPC_SRC"} "$REPO/src/startup/mldr/emu/ppc/macos/run.sh" >"$OUT/ppc.log" 2>&1 || { tail -30 "$OUT/ppc.log"; exit 1; }
	PPC_HOST="$OUT/ppc/build/ppcg_host"
fi
FEX_HOST="${FEX_HOST:-$OUT/fex/fex_host}"
# SKIP_I386=1: no fex_host is built or run and no i386 guest is run (the ppc part only; the i386 guests are still built)
if [ -z "${SKIP_BUILD:-}" ] && [ -z "${SKIP_I386:-}" ] && { [ ! -x "$FEX_HOST" ] || [ -n "${MLDR_DIR:-}" ]; }; then
	env BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$OUT/fex" MLDR_DIR="$MLDR" \
		"$REPO/src/startup/mldr/emu/fex/macos/run.sh" >"$OUT/fex.log" 2>&1 || { tail -30 "$OUT/fex.log"; exit 1; }
	FEX_HOST="$OUT/fex/fex_host"
fi

# 1. PPC classic dylib (-seg1addr 0x10000, slid) + fixed 10.4 + PIE 10.5 guests
cat >"$OUT/g/ppc_lib_extra.s" <<'ASM'
.data
.globl _lib_loc
.private_extern _lib_loc
_lib_loc: .ascii "LIB_SLID\n"
.align 2
.globl _lib_loc_ptr
_lib_loc_ptr: .long _lib_loc
.globl _lib_pair
_lib_pair: .long 0x11223344, 0x55667788
.globl _lib_pair_ptr
_lib_pair_ptr: .long _lib_pair
; a segment of its own behind __DATA: its first word is a relocation that starts exactly where __DATA ends
.section __XDATA,__xptr
_lib_xptr: .long _lib_loc
.section __DATA,__nl_symbol_ptr,non_lazy_symbol_pointers
L_nl_loc: .indirect_symbol _lib_loc
	.long 0
.text
.globl _ppc_slid_msg
_ppc_slid_msg:
	mflr r0
	bcl 20, 31, Lpb
Lpb:
	mflr r6
	mtlr r0
	; the wanted address of _lib_loc comes from the pc, not from a binding: each pointer is compared with it before it is used
	addis r8, r6, ha16(_lib_loc-Lpb)
	addi r8, r8, lo16(_lib_loc-Lpb)
	addis r4, r6, ha16(L_nl_loc-Lpb)
	lwz r4, lo16(L_nl_loc-Lpb)(r4)
	addis r3, r6, ha16(Lnm_nl-Lpb)
	addi r3, r3, lo16(Lnm_nl-Lpb)
	mr r5, r8
	cmpw r4, r8
	bne _classic_report
	addis r4, r6, ha16(_lib_loc_ptr-Lpb)
	lwz r4, lo16(_lib_loc_ptr-Lpb)(r4)
	addis r3, r6, ha16(Lnm_ptr-Lpb)
	addi r3, r3, lo16(Lnm_ptr-Lpb)
	cmpw r4, r8
	bne _classic_report
	addis r4, r6, ha16(_lib_xptr-Lpb)
	lwz r4, lo16(_lib_xptr-Lpb)(r4)
	addis r3, r6, ha16(Lnm_xp-Lpb)
	addi r3, r3, lo16(Lnm_xp-Lpb)
	cmpw r4, r8
	bne _classic_report
	li r3, 1
	li r5, 9
	b _write
Lnm_xp: .asciz "CLASSIC_BAD lib_xptr got=@ want=@\n"
Lnm_nl: .asciz "CLASSIC_BAD nl_loc got=@ want=@\n"
Lnm_ptr: .asciz "CLASSIC_BAD lib_loc_ptr got=@ want=@\n"
ASM
cat "$HERE/classic_binder_report_ppc.s" >>"$OUT/g/ppc_lib_extra.s"
PPC_CC=("$PPC_TOOL-gcc" -O2 -ffreestanding -fno-builtin -fno-stack-protector -I"$MP")
"${PPC_CC[@]}" -fPIC -c "$MP/libsystem_ppc.s" -o "$OUT/lib/libsys_ppc.o"
"${PPC_CC[@]}" -fPIC -c "$OUT/g/ppc_lib_extra.s" -o "$OUT/lib/libext_ppc.o"
"${PPC_CC[@]}" -fPIC -c "$MP/libsystem_exit_ppc.s" -o "$OUT/lib/libexit_ppc.o"
"$LD64" -arch ppc -dylib -macosx_version_min 10.4 -seg1addr 0x10000 -install_name /usr/lib/libSystem.B.dylib \
	-o "$OUT/lib/libSystem_ppc.dylib" "$OUT/lib/libsys_ppc.o" "$OUT/lib/libext_ppc.o" "$OUT/lib/libexit_ppc.o"
"${PPC_CC[@]}" -c "$MP/crt_ppc.s" -o "$OUT/g/crt_ppc.o"
"${PPC_CC[@]}" -c "$MP/hello.c" -o "$OUT/g/hello_ppc.o"
"${PPC_CC[@]}" -c "$MP/io.c" -o "$OUT/g/io_ppc.o"
"$LD64" -arch ppc -macosx_version_min 10.4 -e start -o "$OUT/g/hello_ppc" "$OUT/g/crt_ppc.o" "$OUT/g/hello_ppc.o" "$OUT/lib/libSystem_ppc.dylib"
"$LD64" -arch ppc -macosx_version_min 10.4 -e start -o "$OUT/g/io_ppc" "$OUT/g/crt_ppc.o" "$OUT/g/io_ppc.o" "$OUT/lib/libSystem_ppc.dylib"

cat >"$OUT/g/pie_ppc.s" <<'ASM'
.data
.globl _loc_str
.private_extern _loc_str
_loc_str: .ascii "PIE_LOC!\n"
.align 2
_ext_plus4: .long _lib_pair + 4
_ext_pairptr: .long _lib_pair_ptr
.section __DATA,__nl_symbol_ptr,non_lazy_symbol_pointers
L_nl_loc: .indirect_symbol _loc_str
	.long 0
L_nl_ext: .indirect_symbol _ppc_slid_msg
	.long 0
L_nl_pairptr: .indirect_symbol _lib_pair_ptr
	.long 0
.text
.globl dyld_stub_binding_helper
dyld_stub_binding_helper:
	li r3, 71
	b _exit
.globl _main
_main:
	bcl 20, 31, L1
L1:
	mflr r30
	; each bound value is compared with one that came by another way BEFORE it is used; a difference ends in _classic_report
	addis r4, r30, ha16(L_nl_pairptr-L1)
	lwz r4, lo16(L_nl_pairptr-L1)(r4)
	addis r5, r30, ha16(_ext_pairptr-L1)
	lwz r5, lo16(_ext_pairptr-L1)(r5)
	addis r3, r30, ha16(Lnm_pp-L1)
	addi r3, r3, lo16(Lnm_pp-L1)
	cmpw r4, r5
	bne _classic_report
	mr r29, r4
	addis r3, r30, ha16(L_nl_ext-L1)
	lwz r3, lo16(L_nl_ext-L1)(r3)
	mtctr r3
	bctrl
	addis r7, r30, ha16(_ext_plus4-L1)
	lwz r7, lo16(_ext_plus4-L1)(r7)
	lwz r9, 0(r29)
	addi r9, r9, 4
	addis r3, r30, ha16(Lnm_ext-L1)
	addi r3, r3, lo16(Lnm_ext-L1)
	mr r4, r7
	mr r5, r9
	cmpw r4, r5
	bne _classic_report
	lwz r7, 0(r7)
	lis r8, 0x5566
	ori r8, r8, 0x7788
	cmpw r7, r8
	beq Lpair_ok
	li r3, 73
	bl _exit
Lpair_ok:
	addis r4, r30, ha16(L_nl_loc-L1)
	lwz r4, lo16(L_nl_loc-L1)(r4)
	addis r5, r30, ha16(_loc_str-L1)
	addi r5, r5, lo16(_loc_str-L1)
	addis r3, r30, ha16(Lnm_ls-L1)
	addi r3, r3, lo16(Lnm_ls-L1)
	cmpw r4, r5
	bne _classic_report
	li r3, 1
	li r5, 9
	bl _write
	li r3, 0
	bl _exit
Lnm_pp: .asciz "CLASSIC_BAD indirect_vs_ext_pairptr got=@ want=@\n"
Lnm_ext: .asciz "CLASSIC_BAD ext_plus4 got=@ want=@\n"
Lnm_ls: .asciz "CLASSIC_BAD nl_loc_str got=@ want=@\n"
ASM
cat "$HERE/classic_binder_report_ppc.s" >>"$OUT/g/pie_ppc.s"
"${PPC_CC[@]}" -fPIC -c "$OUT/g/pie_ppc.s" -o "$OUT/g/pie_ppc.o"
"$LD64" -arch ppc -pie -macosx_version_min 10.5 -e start -o "$OUT/g/pie_ppc" "$OUT/g/crt_ppc.o" "$OUT/g/pie_ppc.o" "$OUT/lib/libSystem_ppc.dylib"

# 2. i386 classic dylib (-seg1addr 0x10000, slid) + 10.4 + 10.5 PIE + RX 5-byte __jump_table
cat >"$OUT/g/i386_lib_extra.s" <<'ASM'
.data
.globl _lib_loc
.private_extern _lib_loc
_lib_loc: .ascii "I386SLID\n"
.align 2
.globl _lib_loc_ptr
_lib_loc_ptr: .long _lib_loc
.globl _lib_pair
_lib_pair: .long 0x11223344, 0x55667788
.globl _lib_pair_ptr
_lib_pair_ptr: .long _lib_pair
.section __DATA,__nl_symbol_ptr,non_lazy_symbol_pointers
L_nl_loc: .indirect_symbol _lib_loc
	.long 0
.text
.globl _exit
_exit: jmp __exit
.space 0x3000
.globl _i386_slid_msg
_i386_slid_msg:
	call L1
L1:
	pop %eax
	# the wanted address of _lib_loc comes from the pc, not from a binding: each pointer is compared with it before it is used
	lea _lib_loc-L1(%eax), %ecx
	mov L_nl_loc-L1(%eax), %edx
	cmp %ecx, %edx
	je Lnl_ok
	push %ecx
	push %edx
	lea Lnm_nl-L1(%eax), %eax
	push %eax
	call _classic_report
Lnl_ok:
	mov _lib_loc_ptr-L1(%eax), %edx
	cmp %ecx, %edx
	je Lok
	push %ecx
	push %edx
	lea Lnm_ptr-L1(%eax), %eax
	push %eax
	call _classic_report
Lok:
	push $9
	push %edx
	push $1
	call _write
	add $12, %esp
	ret
Lnm_nl: .asciz "CLASSIC_BAD nl_loc got=@ want=@\n"
Lnm_ptr: .asciz "CLASSIC_BAD lib_loc_ptr got=@ want=@\n"
ASM
cat "$HERE/classic_binder_report_i386.s" >>"$OUT/g/i386_lib_extra.s"
clang -target i386-apple-macos10.4 -c "$LS/libsystem_i386.s" -o "$OUT/lib/libsys_i386.o"
clang -target i386-apple-macos10.4 -c "$OUT/g/i386_lib_extra.s" -o "$OUT/lib/libext_i386.o"
"$LD64" -arch i386 -dylib -macosx_version_min 10.4 -seg1addr 0x10000 -install_name /usr/lib/libSystem.B.dylib \
	-o "$OUT/lib/libSystem_i386.dylib" "$OUT/lib/libext_i386.o" "$OUT/lib/libsys_i386.o"
printf '.text\n.globl dyld_stub_binding_helper\ndyld_stub_binding_helper:\n  push $71\n  call _exit\n' >"$OUT/g/stub_help.s"
clang -target i386-apple-macos10.4 -c "$OUT/g/stub_help.s" -o "$OUT/g/stub_help.o"
I386_CC=(clang -target i386-apple-macos10.4 -O2 -ffreestanding -fno-builtin -fno-stack-protector -fno-pic)
"${I386_CC[@]}" -c "$MI/hello.c" -o "$OUT/g/hello_i386.o"
"${I386_CC[@]}" -c "$MI/io.c" -o "$OUT/g/io_i386.o"
"$LD64" -arch i386 -macosx_version_min 10.4 -e _main -bind_at_load -o "$OUT/g/hello_i386" "$OUT/g/hello_i386.o" "$OUT/g/stub_help.o" "$OUT/lib/libSystem_i386.dylib"
"$LD64" -arch i386 -macosx_version_min 10.4 -e _main -bind_at_load -o "$OUT/g/io_i386" "$OUT/g/io_i386.o" "$OUT/g/stub_help.o" "$OUT/lib/libSystem_i386.dylib"

cat >"$OUT/g/pie_i386.s" <<'ASM'
.data
.globl _loc_str
.private_extern _loc_str
_loc_str: .ascii "I386_PIE\n"
.align 2
_ext_plus4: .long _lib_pair + 4
_ext_pairptr: .long _lib_pair_ptr
.section __DATA,__nl_symbol_ptr,non_lazy_symbol_pointers
L_nl_loc: .indirect_symbol _loc_str
	.long 0
L_nl_ext: .indirect_symbol _i386_slid_msg
	.long 0
L_nl_pairptr: .indirect_symbol _lib_pair_ptr
	.long 0
.text
.globl dyld_stub_binding_helper
dyld_stub_binding_helper:
	push $71
	call _exit
.globl _main
_main:
	call L1
L1:
	pop %ebx
	# each bound value is compared with one that came by another way BEFORE it is used; a difference ends in _classic_report
	mov L_nl_pairptr-L1(%ebx), %esi
	mov _ext_pairptr-L1(%ebx), %eax
	cmp %eax, %esi
	je Lpp_ok
	push %eax
	push %esi
	lea Lnm_pp-L1(%ebx), %eax
	push %eax
	call _classic_report
Lpp_ok:
	mov L_nl_ext-L1(%ebx), %eax
	call *%eax
	mov _ext_plus4-L1(%ebx), %eax
	mov (%esi), %ecx
	add $4, %ecx
	cmp %ecx, %eax
	je Lext_ok
	push %ecx
	push %eax
	lea Lnm_ext-L1(%ebx), %eax
	push %eax
	call _classic_report
Lext_ok:
	cmpl $0x55667788, (%eax)
	je Lpair_ok
	push $73
	call _exit
Lpair_ok:
	mov L_nl_loc-L1(%ebx), %edx
	lea _loc_str-L1(%ebx), %ecx
	cmp %ecx, %edx
	je Lls_ok
	push %ecx
	push %edx
	lea Lnm_ls-L1(%ebx), %eax
	push %eax
	call _classic_report
Lls_ok:
	push $9
	push %edx
	push $1
	call _write
	add $12, %esp
	push $0
	call _exit
Lnm_pp: .asciz "CLASSIC_BAD indirect_vs_ext_pairptr got=@ want=@\n"
Lnm_ext: .asciz "CLASSIC_BAD ext_plus4 got=@ want=@\n"
Lnm_ls: .asciz "CLASSIC_BAD nl_loc_str got=@ want=@\n"
ASM
cat "$HERE/classic_binder_report_i386.s" >>"$OUT/g/pie_i386.s"
clang -target i386-apple-macos10.5 -c "$OUT/g/pie_i386.s" -o "$OUT/g/pie_i386.o"
"$LD64" -arch i386 -pie -macosx_version_min 10.5 -e _main -o "$OUT/g/pie_i386" "$OUT/g/pie_i386.o" "$OUT/lib/libSystem_i386.dylib"

cat >"$OUT/g/jmp_i386.s" <<'ASM'
.section __TEXT,__jump_table,symbol_stubs,pure_instructions,5
L_jw: .indirect_symbol _write
	hlt; hlt; hlt; hlt; hlt
L_je: .indirect_symbol _exit
	hlt; hlt; hlt; hlt; hlt
.data
_jmsg: .ascii "JUMP5_OK\n"
.section __DATA,__nl_symbol_ptr,non_lazy_symbol_pointers
L_nl_w: .indirect_symbol _write
	.long 0
.text
.globl _main
_main:
	call L1
L1:
	pop %ebx
	# the stub (found from the operand of the call below) must hold a jump (0xe9) BEFORE it is called: a defect that leaves the filler (hlt) shows here, not as a crash at the stub
	lea Lcw-L1(%ebx), %ecx
	add -4(%ecx), %ecx
	movzbl (%ecx), %eax
	cmp $0xe9, %eax
	je Lj_op
	push $0xe9
	push %eax
	lea Lnm_jw-L1(%ebx), %eax
	push %eax
	call _classic_report
Lj_op:
	# and the jump must lead where the indirect pointer of the same symbol leads (two binder paths)
	mov 1(%ecx), %eax
	lea 5(%ecx,%eax), %eax
	mov L_nl_w-L1(%ebx), %edx
	cmp %edx, %eax
	je Lj_ok
	push %edx
	push %eax
	lea Lnm_jt-L1(%ebx), %eax
	push %eax
	call _classic_report
Lj_ok:
	lea _jmsg-L1(%ebx), %edx
	push $9
	push %edx
	push $1
	call L_jw
Lcw:
	add $12, %esp
	push $0
	call L_je
Lnm_jw: .asciz "CLASSIC_BAD jump_stub_opcode got=@ want=@\n"
Lnm_jt: .asciz "CLASSIC_BAD jump_stub_target got=@ want=@\n"
ASM
cat "$HERE/classic_binder_report_i386.s" >>"$OUT/g/jmp_i386.s"
clang -target i386-apple-macos10.4 -c "$OUT/g/jmp_i386.s" -o "$OUT/g/jmp_i386.o"
"$LD64" -arch i386 -macosx_version_min 10.4 -e _main -o "$OUT/g/jmp_i386" "$OUT/g/jmp_i386.o" "$OUT/g/stub_help.o" "$OUT/lib/libSystem_i386.dylib"

for f in "$OUT/lib/libSystem_ppc.dylib" "$OUT/g/hello_ppc" "$OUT/g/io_ppc" "$OUT/g/pie_ppc" \
		"$OUT/lib/libSystem_i386.dylib" "$OUT/g/hello_i386" "$OUT/g/io_i386" "$OUT/g/pie_i386" "$OUT/g/jmp_i386"; do
	! otool -l "$f" | grep -q LC_DYLD_INFO || fail "$f must omit LC_DYLD_INFO"
	otool -l "$f" | grep -q LC_DYSYMTAB || fail "$f missing LC_DYSYMTAB"
done

# Not through first_window.sh: small programs of our own, no window, on hosts built here with a libSystem of this test. So the guest's home and
# temporary folders are set here: a guest without them uses the real home of the user.
mkdir -p "$OUT/guest-home"
export HOME="$OUT/guest-home" CFFIXED_USER_HOME="$OUT/guest-home" TMPDIR="$OUT/guest-home/"
printf 'file content\n' >"$OUT/in.txt"
for core in $CORES; do
	export DARLING_PPC_CORE="$core" DARWIN_PPC_INTERPRETED_HITS=0
	out="$("$PPC_HOST" --libsystem "$OUT/lib/libSystem_ppc.dylib" "$OUT/g/pie_ppc" 2>"$OUT/e")" || { hrc=$?; fail "host run: rc=$hrc: $(tail -1 "$OUT/e")"; }
	[ "$out" = "$(printf 'LIB_SLID\nPIE_LOC!')" ] || fail "ppc $core pie: '$out'"
	out="$("$PPC_HOST" --libsystem "$OUT/lib/libSystem_ppc.dylib" "$OUT/g/hello_ppc" 0 2>"$OUT/e")" || { hrc=$?; fail "host run: rc=$hrc: $(tail -1 "$OUT/e")"; }
	[ "$out" = "hello from the ppc guest" ] && grep -q "rosetta_translated=0" "$OUT/e" || fail "ppc $core hello"
	rm -f "$OUT/p.out"
	out="$("$PPC_HOST" --libsystem "$OUT/lib/libSystem_ppc.dylib" "$OUT/g/io_ppc" "$OUT/in.txt" "$OUT/p.out" 2>"$OUT/e")" || { hrc=$?; fail "host run: rc=$hrc: $(tail -1 "$OUT/e")"; }
	[ "$out" = "$(printf 'table-0 table-1\nfile content\nio ok')" ] || fail "ppc $core io"
done

if [ -z "${SKIP_I386:-}" ]; then
expect_i386() {
	local want="$1"; shift
	local out
	out="$("$FEX_HOST" --mode i386 --libsystem "$OUT/lib/libSystem_i386.dylib" "$@" 2>"$OUT/e")" || { hrc=$?; fail "host run: rc=$hrc: $(tail -1 "$OUT/e")"; }
	[ "$out" = "$want" ] && grep -q "rosetta_translated=0" "$OUT/e" || fail "i386 $* got '$out'"
}
# the guests that compare bound values before they use them (the jump stub, then the library and pointers) run first: a defect shows there with a line of its own
python3 -I "$HERE/classic_binder_craft.py" make_jump5 "$OUT/g/jmp_i386" "$OUT/g/jmp5_i386"
expect_i386 "JUMP5_OK" "$OUT/g/jmp5_i386"
expect_i386 "$(printf 'I386SLID\nI386_PIE')" "$OUT/g/pie_i386"
expect_i386 "hello from the guest" "$OUT/g/hello_i386" 0 0
rm -f "$OUT/i.out"
expect_i386 "$(printf 'table-0 table-1\nfile content\nio ok')" "$OUT/g/io_i386" "$OUT/in.txt" "$OUT/i.out"
fi

expect_bad() {
	local host="$1" mode_arg="$2" lib="$3" bin="$4" mut="$5" want="$6" rc=0
	local mutbin="$OUT/g/mut_${mode_arg##* }_$mut"
	python3 -I "$HERE/classic_binder_craft.py" "$mut" "$bin" "$mutbin"
	# shellcheck disable=SC2086
	"$host" $mode_arg --libsystem "$lib" "$mutbin" >"$OUT/o" 2>"$OUT/e" || rc=$?
	{ [ "$rc" = 70 ] && [ ! -s "$OUT/o" ] && grep -qF -- "$want" "$OUT/e"; } || fail "neg $mut ($bin): rc=$rc $(tail -2 "$OUT/e")"
}
for spec in "scattered_ext:bind scattered relocations unsupported" "bad_ext:bind unsupported external relocation" \
	"ext_nonext:bind unsupported external relocation" "ext_oob:bind relocation outside mapped segment" \
	"ext_straddle:bind relocation outside mapped segment" "ext_ro:bind target segment not writable" \
	"prebound:bind prebound image with external relocations unsupported" "flat:bind flat namespace unsupported" "split_segs:bind split segments unsupported" \
	"sym_idx:bind symbol index out of range" "sym_stab:bind unsupported relocation symbol type" \
	"sym_abs:bind unsupported relocation symbol type" "sym_undef_local:bind unsupported relocation symbol type" \
	"special_ord:bind special classic ordinal unsupported" "bad_ord:bind dylib ordinal out of range" \
	"extrel_trunc:bind info outside the mapped file"; do
	expect_bad "$PPC_HOST" "" "$OUT/lib/libSystem_ppc.dylib" "$OUT/g/hello_ppc" "${spec%%:*}" "${spec#*:}"
done
if [ -z "${SKIP_I386:-}" ]; then
for spec in "scattered_loc:rebase scattered relocations unsupported" "bad_loc:rebase unsupported local relocation" \
	"loc_pcrel:rebase unsupported local relocation" "loc_ext:rebase unsupported local relocation" \
	"loc_len:rebase unsupported local relocation" "ind_trunc:bind info outside the mapped file" \
	"ind_oob:bind indirect symbol range out of bounds" "ind_unaligned:bind indirect section size unaligned" \
	"ind_special:bind unsupported special indirect symbol" "locrel_trunc:rebase info outside the mapped file" \
	"stub_bad_w:bind unsupported writable stub section" "ptr_oob:section outside segment"; do
	expect_bad "$FEX_HOST" "--mode i386" "$OUT/lib/libSystem_i386.dylib" "$OUT/g/pie_i386" "${spec%%:*}" "${spec#*:}"
done
expect_bad "$FEX_HOST" "--mode i386" "$OUT/lib/libSystem_i386.dylib" "$OUT/g/jmp5_i386" "stub_local_ind" "bind local indirect stub unsupported"
python3 -I "$HERE/classic_binder_craft.py" missing_sym "$OUT/lib/libSystem_i386.dylib" "$OUT/lib/mut_lib_ms.dylib"
rc=0; "$FEX_HOST" --mode i386 --libsystem "$OUT/lib/mut_lib_ms.dylib" "$OUT/g/pie_i386" >"$OUT/o" 2>"$OUT/e" || rc=$?
{ [ "$rc" = 70 ] && grep -qF -- "bind symbol not found" "$OUT/e"; } || fail "neg missing_sym: rc=$rc $(tail -2 "$OUT/e")"
python3 -I "$HERE/classic_binder_craft.py" hi32_sym "$OUT/lib/libSystem_i386.dylib" "$OUT/lib/mut_lib_hi32.dylib"
rc=0; "$FEX_HOST" --mode i386 --libsystem "$OUT/lib/mut_lib_hi32.dylib" "$OUT/g/jmp5_i386" >"$OUT/o" 2>"$OUT/e" || rc=$?
{ [ "$rc" = 70 ] && grep -qF -- "bind bound address does not fit 32 bits" "$OUT/e"; } || fail "neg hi32_sym: rc=$rc $(tail -2 "$OUT/e")"
fi

echo "classic_binder OK${SKIP_I386:+ (ppc part only, SKIP_I386 set)}"
