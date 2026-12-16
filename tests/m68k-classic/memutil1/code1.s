| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the Memory Manager Utilities fixture: PtrToHand, HandToHand, PtrAndHand, HandAndHand and PtrToXHand with their registers (Inside
| Macintosh: Memory, "Memory Manager Utilities"), and NumToString and StringToNum, the selectors 0 and 1 of _Pack7 (Inside Macintosh: Text).
| Writes the result record to the file "MUTIL1.result" and calls _ExitToShell.
	.include "memutil1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w d7				| the sum of the errors

	| 8 bytes "ABCDEFGH" to work with
	move.l #0x41424344,G_SRC(a5)
	move.l #0x45464748,G_SRC + 4(a5)
	move.l #0x58590000,G_SRC + 8(a5)	| "XY"

	| PtrToHand: a new handle with the 8 bytes
	lea G_SRC(a5),a0
	moveq #8,d0
	.word _PtrToHand
	add.w d0,d7
	move.l a0,a4				| the first handle
	move.l a4,a0
	.word _GetHandleSize
	move.w d0,G_RECORD + R_P2H_SIZE(a5)
	move.l (a4),a1
	move.l (a1)+,G_RECORD + R_P2H_DATA(a5)
	move.l (a1),G_RECORD + R_P2H_DATA + 4(a5)

	| HandToHand: A0 in and out
	move.l a4,a0
	.word _HandToHand
	add.w d0,d7
	move.l a0,a3				| the copy
	move.l a3,a0
	.word _GetHandleSize
	move.w d0,G_RECORD + R_H2H_SIZE(a5)
	move.l (a3),a1
	move.l (a1)+,G_RECORD + R_H2H_DATA(a5)
	move.l (a1),G_RECORD + R_H2H_DATA + 4(a5)
	cmp.l a3,a4
	beq 2f
	move.w #1,G_RECORD + R_H2H_DIFF(a5)
2:
	| PtrAndHand: "XY" appended to the copy
	lea G_SRC + 8(a5),a0
	move.l a3,a1
	moveq #2,d0
	.word _PtrAndHand
	add.w d0,d7
	move.l a3,a0
	.word _GetHandleSize
	move.w d0,G_RECORD + R_PAH_SIZE(a5)
	move.l (a3),a1
	move.l (a1)+,G_RECORD + R_PAH_DATA(a5)
	move.l (a1)+,G_RECORD + R_PAH_DATA + 4(a5)
	move.w (a1),G_RECORD + R_PAH_DATA + 8(a5)

	| HandAndHand: the first handle (8 bytes) appended to the copy
	move.l a4,a0
	move.l a3,a1
	.word _HandAndHand
	add.w d0,d7
	move.l a3,a0
	.word _GetHandleSize
	move.w d0,G_RECORD + R_HAH_SIZE(a5)

	| PtrToXHand: 5 bytes into the first handle, which is resized to them
	lea G_SRC(a5),a0
	move.l a4,a1
	moveq #5,d0
	.word _PtrToXHand
	add.w d0,d7
	move.l a4,a0
	.word _GetHandleSize
	move.w d0,G_RECORD + R_P2X_SIZE(a5)
	move.w d7,G_RECORD + R_ERRS(a5)

	| a NIL handle is nilHandleErr
	sub.l a0,a0
	.word _HandToHand
	move.w d0,G_RECORD + R_NIL_ERR(a5)

	| NumToString: -12345 in D0, the string in A0; the selector 0 is on the stack
	move.l #-12345,d0
	lea G_STR(a5),a0
	move.w #0,-(sp)
	.word _Pack7
	lea G_STR(a5),a0
	lea G_RECORD + R_NUM2STR(a5),a1
	move.l (a0)+,(a1)+
	move.l (a0),(a1)

	| StringToNum: the string "-4321" in A0, the number back in D0; the selector 1
	lea G_STR(a5),a0
	move.b #5,(a0)+
	move.b #'-',(a0)+
	move.b #'4',(a0)+
	move.b #'3',(a0)+
	move.b #'2',(a0)+
	move.b #'1',(a0)
	lea G_STR(a5),a0
	move.w #1,-(sp)
	.word _Pack7
	move.l d0,G_RECORD + R_STR2NUM(a5)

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
result_name:	.byte 13
	.ascii "MUTIL1.result"
