| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the string traps fixture strings1, a 24-bit application. It calls _CmpString, _RelString and _UprString on text in registers
| (A0, A1, D0) with and without the ,MARKS and ,CASE modifiers, and writes the results to the file "STRINGS1.result".
	.include "strings1.inc"
	.text
seg1_start:
	.word 0, 1

	.macro COMPARE word, s1, l1, s2, l2, field
	lea \s1(pc),a0
	lea \s2(pc),a1
	move.l #(\l1 << 16) + \l2,d0
	.word \word
	move.l d0,G_RECORD + \field(a5)
	.endm

	.macro UPPER word, field
	lea upr_text(pc),a0
	lea G_BUF(a5),a1
	move.l (a0),(a1)
	lea G_BUF(a5),a0
	moveq #4,d0
	.word \word
	move.l G_BUF(a5),G_RECORD + \field(a5)
	.endm

main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf

	move.w #1,G_RECORD + R_STAGE(a5)
	COMPARE _CmpString, cafe_up, 4, cafe_lo, 4, R_C0
	COMPARE _CmpString_CASE, cafe_up, 4, cafe_lo, 4, R_C1
	COMPARE _CmpString, ab, 2, abc, 3, R_C2
	move.w #2,G_RECORD + R_STAGE(a5)
	COMPARE _CmpString_MARKS, cafe_acute, 4, cafe_lo, 4, R_C3
	COMPARE _CmpString, cafe_acute, 4, cafe_lo, 4, R_C4
	move.w #3,G_RECORD + R_STAGE(a5)
	COMPARE _RelString, abc, 3, abd, 3, R_R0
	COMPARE _RelString, abd, 3, abc, 3, R_R1
	COMPARE _RelString, abc, 3, abc_up, 3, R_R2
	COMPARE _RelString_CASE, abc, 3, abc_up, 3, R_R3
	COMPARE _RelString, ligature, 1, a, 1, R_R4
	COMPARE _RelString, ligature, 1, b, 1, R_R5
	move.w #4,G_RECORD + R_STAGE(a5)
	UPPER _UprString, R_U0
	UPPER _UprString_MARKS, R_U1
	move.w #5,G_RECORD + R_STAGE(a5)
	bsr write_result
	.word _ExitToShell

write_result:
	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_pb
	bsr set_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne 20f
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
20:	rts

clear_pb:
	lea G_PB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	rts

set_name:
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	rts

	.even
cafe_up:	.ascii "Cafe"
cafe_lo:	.ascii "CAFE"
cafe_acute:	.byte 0x63, 0x61, 0x66, 0x8E		| "caf" and e acute (Mac OS Roman 0x8E)
ab:		.ascii "ab"
abc:		.ascii "abc"
abd:		.ascii "abd"
abc_up:		.ascii "ABC"
a:		.ascii "a"
b:		.ascii "b"
ligature:	.byte 0xBE				| ae (Mac OS Roman 0xBE)
upr_text:	.byte 0x61, 0x62, 0x63, 0x8E		| "abc" and e acute
result_name:	.byte 15
	.ascii "STRINGS1.result"
