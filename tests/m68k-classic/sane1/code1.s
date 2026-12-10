| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the SANE fixture. A pure 68k program that calls the SANE packages as Apple Numerics Manual (2nd ed.), chapters 19 to 25,
| describe: FP68K (_FP68K, operand addresses and then the opword), Elems68K (_Elems68K) and DecStr68K (_DecStr68K); a halt handler
| as the manual's example. Writes the result record to the file "SANE1.result" and calls _ExitToShell.
	.include "sane1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	| the default environment
	clr.w G_ENVW(a5)
	pea G_ENVW(a5)
	move.w #0x0001,-(sp)			| FSETENV
	.word _FP68K

	| FX2S: 1/3 as an extended number to single
	move.w #0x3FFD,G_A(a5)
	move.l #0xAAAAAAAA,G_A + 2(a5)
	move.l #0xAAAAAAAB,G_A + 6(a5)
	pea G_A(a5)
	pea G_RECORD + R_SGL(a5)
	move.w #0x1010,-(sp)			| FX2S
	.word _FP68K

	| FX2I: 2.5 to a 16-bit integer, to even
	move.w #0x4000,G_A(a5)
	move.l #0xA0000000,G_A + 2(a5)
	clr.l G_A + 6(a5)
	pea G_A(a5)
	pea G_RECORD + R_INT(a5)
	move.w #0x2010,-(sp)			| FX2I
	.word _FP68K
	pea G_RECORD + R_ENV1(a5)
	move.w #0x0003,-(sp)			| FGETENV
	.word _FP68K

	| FDEC2X and FX2D: the decimal record 314e-2 to extended and on to double
	bsr set_decimal
	pea G_DEC(a5)
	pea G_A(a5)
	move.w #0x0009,-(sp)			| FDEC2X
	.word _FP68K
	pea G_A(a5)
	pea G_RECORD + R_DBL(a5)
	move.w #0x0810,-(sp)			| FX2D
	.word _FP68K

	| FCLASSX of +Inf
	move.w #0x7FFF,G_A(a5)
	clr.l G_A + 2(a5)
	clr.l G_A + 6(a5)
	pea G_A(a5)
	pea G_RECORD + R_CLASS(a5)
	move.w #0x001C,-(sp)			| FCLASSX
	.word _FP68K

	| Elems68K: FEXP2X of 3, then to double
	move.w #0x4000,G_A(a5)
	move.l #0xC0000000,G_A + 2(a5)
	clr.l G_A + 6(a5)
	pea G_A(a5)
	move.w #0x000A,-(sp)			| FEXP2X
	.word _Elems68K
	pea G_A(a5)
	pea G_RECORD + R_EXP2(a5)
	move.w #0x0810,-(sp)			| FX2D
	.word _FP68K

	| DecStr68K: FDEC2STR of 314e-2, floating style with 5 digits
	bsr set_decimal
	clr.w G_FORM(a5)
	move.w #5,G_FORM + 2(a5)
	pea G_FORM(a5)
	pea G_DEC(a5)
	pea G_RECORD + R_STR(a5)
	move.w #0x0003,-(sp)			| FDEC2STR
	.word _DecStr68K

	| the halt mechanism: a halt vector, the divide-by-zero halt enabled, 1 / 0
	lea halt_handler(pc),a0
	move.l a0,G_HV(a5)
	pea G_HV(a5)
	move.w #0x0005,-(sp)			| FSETHV
	.word _FP68K
	move.w #0x0008,G_ENVW(a5)
	pea G_ENVW(a5)
	move.w #0x0001,-(sp)			| FSETENV
	.word _FP68K
	move.w #0x3FFF,G_A(a5)
	move.l #0x80000000,G_A + 2(a5)
	clr.l G_A + 6(a5)
	clr.w G_B(a5)
	clr.l G_B + 2(a5)
	clr.l G_B + 6(a5)
	pea G_B(a5)
	pea G_A(a5)
	move.w #0x0006,-(sp)			| FDIVX
	.word _FP68K
	move.w G_A(a5),G_RECORD + R_HALT_RES(a5)
	pea G_RECORD + R_ENV2(a5)
	move.w #0x0003,-(sp)			| FGETENV
	.word _FP68K

	bsr write_result
	.word _ExitToShell

| the halt handler of the Numerics Manual's example: it counts, then clears the 18 bytes of the frame and returns into the package
halt_handler:
	addq.w #1,G_RECORD + R_HALTS(a5)
	move.l (sp)+,a0
	adda.w #18,sp
	jmp (a0)

| the decimal record 314e-2: sign 0, exponent -2, the digits "314"
set_decimal:
	clr.w G_DEC(a5)
	move.w #-2,G_DEC + 2(a5)
	move.b #3,G_DEC + 4(a5)
	move.b #'3',G_DEC + 5(a5)
	move.b #'1',G_DEC + 6(a5)
	move.b #'4',G_DEC + 7(a5)
	rts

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
result_name:	.byte 12
	.ascii "SANE1.result"
