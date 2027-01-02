| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the crsrvec1 fixture: main. Reads the cursor jump vectors in low memory and the trap addresses of the cursor traps and of _SwapMMUMode,
| calls HideCursor, ShieldCursor, ShowCursor (twice) and ObscureCursor through the vectors, checking after each call that the stack is balanced and that
| D3-D7 and A2-A4 are kept, calls _SwapMMUMode through its OS trap table slot (0x574) as such a program does, writes the result record to CRSRVEC1.result, then _ExitToShell.
	.include "crsrvec1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	move.l JHideCursor,G_RECORD + R_VEC_HIDE(a5)
	move.l JShowCursor,G_RECORD + R_VEC_SHOW(a5)
	move.l JShieldCursor,G_RECORD + R_VEC_SHIELD(a5)
	move.l JCrsrObscure,G_RECORD + R_VEC_OBSCURE(a5)
	move.l JVector574,G_RECORD + R_VEC_574(a5)
	move.w #_HideCursor,d0
	.word _GetToolTrapAddress
	move.l a0,G_RECORD + R_TRAP_HIDE(a5)
	move.w #_ShowCursor,d0
	.word _GetToolTrapAddress
	move.l a0,G_RECORD + R_TRAP_SHOW(a5)
	move.w #_ObscureCursor,d0
	.word _GetToolTrapAddress
	move.l a0,G_RECORD + R_TRAP_OBSCURE(a5)
	move.w #_SwapMMUMode,d0
	.word _GetOSTrapAddress
	move.l a0,G_RECORD + R_TRAP_SWAP(a5)
	| a vector that is still 0 would send the calls below to address 0: stop and write what was read
	tst.l G_RECORD + R_VEC_HIDE(a5)
	beq results
	tst.l G_RECORD + R_VEC_SHOW(a5)
	beq results
	tst.l G_RECORD + R_VEC_SHIELD(a5)
	beq results
	tst.l G_RECORD + R_VEC_OBSCURE(a5)
	beq results
	tst.l G_RECORD + R_VEC_574(a5)
	beq results
	bsr keep_fill
	| HideCursor through JHideCursor: no arguments
	move.l sp,G_SP(a5)
	move.l JHideCursor,a0
	jsr (a0)
	moveq #0,d0
	bsr keep_check
	| ShieldCursor through JShieldCursor: the rectangle (10,20)-(100,200) in global coordinates by value, top-left first
	move.l sp,G_SP(a5)
	move.l #0x000A0014,-(sp)	| top 10, left 20
	move.l #0x006400C8,-(sp)	| bottom 100, right 200
	move.l JShieldCursor,a0
	jsr (a0)
	moveq #1,d0
	bsr keep_check
	| ShowCursor through JShowCursor, once for each of the calls above
	move.l sp,G_SP(a5)
	move.l JShowCursor,a0
	jsr (a0)
	moveq #2,d0
	bsr keep_check
	move.l sp,G_SP(a5)
	move.l JShowCursor,a0
	jsr (a0)
	moveq #3,d0
	bsr keep_check
	| ObscureCursor through JCrsrObscure
	move.l sp,G_SP(a5)
	move.l JCrsrObscure,a0
	jsr (a0)
	moveq #4,d0
	bsr keep_check
	| the OS trap table's slot of _SwapMMUMode (0x574) with D0 = 1, then back with what it answered
	move.l sp,G_SP(a5)
	moveq #1,d0
	move.l JVector574,a0
	jsr (a0)
	moveq #0,d1
	move.b d0,d1
	move.w d1,G_RECORD + R_MODE_VEC(a5)
	move.l JVector574,a0
	jsr (a0)
	moveq #5,d0
	bsr keep_check
	moveq #1,d0
	.word _SwapMMUMode
	moveq #0,d1
	move.b d0,d1
	move.w d1,G_RECORD + R_MODE_TRAP(a5)
	.word _SwapMMUMode
results:
	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne finish
10:	bsr clear_pb
	bsr set_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne finish
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
finish:
	.word _ExitToShell

| D3-D7 and A2-A4 get known values
keep_fill:
	move.l #KEEP_D,d3
	move.l d3,d4
	move.l d3,d5
	move.l d3,d6
	move.l d3,d7
	move.l #KEEP_A,a2
	move.l a2,a3
	move.l a2,a4
	rts

| after the call numbered D0: counts it, and sets bit D0 of R_BAD if sp is not what it was before the call or a kept register changed;
| then fills the kept registers again. Called with bsr, so sp here is 4 below the caller's.
keep_check:
	addq.w #1,G_RECORD + R_CALLS(a5)
	lea 4(sp),a0
	cmpa.l G_SP(a5),a0
	bne 1f
	cmp.l #KEEP_D,d3
	bne 1f
	cmp.l #KEEP_D,d4
	bne 1f
	cmp.l #KEEP_D,d5
	bne 1f
	cmp.l #KEEP_D,d6
	bne 1f
	cmp.l #KEEP_D,d7
	bne 1f
	cmpa.l #KEEP_A,a2
	bne 1f
	cmpa.l #KEEP_A,a3
	bne 1f
	cmpa.l #KEEP_A,a4
	beq 2f
1:	move.w G_RECORD + R_BAD(a5),d1
	bset d0,d1
	move.w d1,G_RECORD + R_BAD(a5)
2:	bra keep_fill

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

result_name:	.byte 15
	.ascii "CRSRVEC1.result"
