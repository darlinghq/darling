| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the cdefpk1 fixture: a control whose definition function is the 'CDEF' resource 120, which the file keeps packed (every bit flipped). The program
| patches the Resource Manager's check-load vector ($A0FC) with a routine that reads the packed bytes with a Read call on the file reference number of the
| map and flips them back, so that the control definition NewControl loads is the unpacked one, as a program that packs its resources has it work on a
| Mac. Writes the result record to "CDEFPK1.result" and calls _ExitToShell.
	.include "cdefpk1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w G_CALLS(a5)
	clr.w G_FIRST(a5)
	move.w #0xFC,d0
	.word _GetOSTrapAddress
	move.l a0,G_OLD(a5)
	lea hook(pc),a0
	move.w #0xFC,d0
	.word _SetOSTrapAddress

	lea G_RECT(a5),a0			| the window: 40,40 to 240,240
	move.w #40,(a0)+
	move.w #40,(a0)+
	move.w #240,(a0)+
	move.w #240,(a0)
	clr.l -(sp)
	clr.l -(sp)
	pea G_RECT(a5)
	pea title(pc)
	clr.w -(sp)
	clr.w -(sp)
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewCWindow
	move.l (sp)+,a3

	lea G_RECT(a5),a0			| the control: 10,10 to 30,110
	move.w #10,(a0)+
	move.w #10,(a0)+
	move.w #30,(a0)+
	move.w #110,(a0)
	clr.l -(sp)				| the ControlHandle
	move.l a3,-(sp)			| the window
	pea G_RECT(a5)
	pea title(pc)
	clr.w -(sp)				| visible: false
	clr.w -(sp)				| value 0
	clr.w -(sp)				| min 0
	move.w #1,-(sp)			| max 1
	move.w #CDEF_ID * 16,-(sp)		| procID: the definition function is the CDEF resource 120, variation 0
	clr.l -(sp)				| refCon
	.word _NewControl
	move.l (sp)+,a4
	move.l a4,G_RECORD + R_CONTROL(a5)
	move.w G_CALLS(a5),G_RECORD + R_CALLS(a5)
	move.w G_FIRST(a5),G_RECORD + R_FIRST(a5)
	move.l a4,d0
	beq 2f
	move.l a4,-(sp)
	.word _DisposeControl
2:	move.l a3,-(sp)
	.word _DisposeWindow
	bsr write_result
	.word _ExitToShell

| The routine in the $A0FC vector: A2 is the reference of the resource in the map (the ID at 0, the 3-byte offset of the data in the file after the
| attribute byte at 4, the handle at 8), A4 the handle of the map (the offset of the data in its first long, the file reference number at 20). It unpacks
| the 'CDEF' resource 120 into the empty handle and leaves it in the reference; any other resource goes to the old routine.
hook:
	cmp.w #CDEF_ID,(a2)
	beq cdef_hook
	move.l G_OLD(a5),a1
	jmp (a1)

cdef_hook:
	movem.l d2-d4/a3,-(sp)
	link a6,#FRAME
	addq.w #1,G_RECORD + R_HOOKS(a5)
	move.l (a4),a1
	move.l 4(a2),d1
	and.l #0x00FFFFFF,d1
	add.l (a1),d1			| the position of the length of the data
	move.l d1,d4
	moveq #4,d2
	lea -8(a6),a3
	bsr read_at
	tst.w d0
	bne hook_fail
	move.l -8(a6),d3		| the length of the data
	move.l 8(a2),a0
	move.l d3,d0
	.word _ReallocateHandle
	tst.w d0
	bne hook_fail
	move.l d4,d1
	addq.l #4,d1
	move.l d3,d2
	move.l 8(a2),a0
	move.l (a0),a3
	bsr read_at			| the bytes go into the handle's block
	tst.w d0
	bne hook_fail
	move.l 8(a2),a0
	move.l (a0),a1
	move.l d3,d2
	subq.l #1,d2
3:	not.b (a1)+			| every bit flipped back
	dbra d2,3b
	move.l 8(a2),a0
	unlk a6
	movem.l (sp)+,d2-d4/a3
	rts

hook_fail:
	unlk a6
	movem.l (sp)+,d2-d4/a3
	sub.l a0,a0
	rts

| Read d2 bytes at the position d1 of the file of the map into a3; the result in d0. The parameter block is in the frame of A6.
read_at:
	lea FRAME(a6),a0
	moveq #PB_SIZE / 4 - 1,d0
4:	clr.l (a0)+
	dbra d0,4b
	lea FRAME(a6),a0
	move.l (a4),a1
	move.w 20(a1),IO_REFNUM(a0)
	move.l a3,IO_BUFFER(a0)
	move.l d2,IO_REQCOUNT(a0)
	move.w #FS_FROM_START,IO_POSMODE(a0)
	move.l d1,IO_POSOFFSET(a0)
	.word _Read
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
result_name:	.byte 14
	.ascii "CDEFPK1.result"

title:	.byte 1
	.ascii "T"
	.even
