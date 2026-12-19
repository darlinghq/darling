| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the ReallocateHandle and EmptyHandle fixture: EmptyHandle frees a handle's block and leaves the master pointer NIL, ReallocateHandle
| gives an empty handle a block of the size or fails with memFullErr and leaves it empty, EmptyHandle on a locked handle is memPurErr and on a NIL
| handle nilHandleErr (Inside Macintosh: Memory, Memory Manager, "Allocating and Releasing Relocatable Blocks"). Writes the result record to the file
| "MREALLOC1.result" and calls _ExitToShell.
	.include "memrealloc1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	moveq #16,d0
	.word _NewHandle
	move.l a0,a4				| the handle
	move.l (a4),a1
	move.l #0x41424344,(a1)

	move.l a4,a0
	.word _EmptyHandle
	move.w d0,G_RECORD + R_E_EMPTY(a5)
	move.l (a4),G_RECORD + R_MASTER_EMPTY(a5)

	move.l a4,a0
	moveq #32,d0
	.word _ReallocateHandle
	move.w d0,G_RECORD + R_E_REALLOC(a5)
	move.l a4,a0
	.word _GetHandleSize
	move.w d0,G_RECORD + R_SIZE(a5)
	move.l (a4),d0
	beq 2f
	move.w #1,G_RECORD + R_HAS_BLOCK(a5)
	move.l d0,a1
	move.l #0x5A595857,(a1)
	move.l #0x56555453,28(a1)
	move.l (a1),G_RECORD + R_DATA(a5)
	move.l 28(a1),G_RECORD + R_DATA + 4(a5)
2:
	| a request that cannot be met leaves the handle empty
	move.l a4,a0
	.word _EmptyHandle
	move.l a4,a0
	move.l #0x70000000,d0
	.word _ReallocateHandle
	move.w d0,G_RECORD + R_E_FULL(a5)
	move.l (a4),G_RECORD + R_MASTER_FULL(a5)

	| a locked block stays
	move.l a4,a0
	moveq #8,d0
	.word _ReallocateHandle
	move.l a4,a0
	.word _HLock
	move.l a4,a0
	.word _EmptyHandle
	move.w d0,G_RECORD + R_E_LOCKED(a5)
	tst.l (a4)
	beq 3f
	move.w #1,G_RECORD + R_LOCKED_HAS(a5)
3:
	sub.l a0,a0
	.word _EmptyHandle
	move.w d0,G_RECORD + R_E_NIL(a5)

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
result_name:	.byte 16
	.ascii "MREALLOC1.result"
