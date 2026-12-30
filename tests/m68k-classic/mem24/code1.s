| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the 24-bit heap fixture. A program written for 24-bit addressing: it keeps flags in the high byte of master pointers
| (BSET, BCLR), dereferences handles whose master pointers have flags and passes the pointers to the Toolbox, lets the Memory Manager
| purge a purgeable handle and keep a locked one, and reads a resource through its handle. Writes the result record to the file
| "MEM24.result" and calls _ExitToShell. It must run on a 68000 (24 address lines) and, with a SIZE resource that does not say
| 32-bit compatible, on a 68030 in 24-bit mode. Inside Macintosh volume II, "The Memory Manager": master pointers, locking, purging.
	.include "mem24.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	| a purgeable handle first, while the heap is empty: a request for more than is free purges it
	move.l #0x1000,d0
	.word _NewHandle
	move.l a0,a4
	move.l a4,a0
	.word _HPurge
	.word _FreeMem
	move.l d0,d3
	tst.l d3
	ble 2f
	move.w #1,G_RECORD + R_FREE_OK(a5)
2:	move.l d3,d0
	addq.l #8,d0
	.word _NewHandle			| needs the room of the purgeable handle
	move.l a0,G_BIG(a5)
	tst.l (a4)
	bne 3f
	move.w #1,G_RECORD + R_PURGED_NIL(a5)
3:	move.l a4,a0
	.word _HGetState
	and.w #0xFF,d0
	move.w d0,G_RECORD + R_PURGED_STATE(a5)
	move.l G_BIG(a5),a0
	.word _DisposeHandle

	| a locked purgeable handle is not purged, even for a request that cannot be met
	move.l #0x1000,d0
	.word _NewHandle
	move.l a0,a4
	move.l a4,a0
	.word _HPurge
	move.l a4,a0
	.word _HLock
	.word _FreeMem
	add.l #0x2000,d0
	.word _NewHandle			| fails: memFullErr
	tst.l (a4)
	beq 4f
	move.w #1,G_RECORD + R_LOCKED_KEPT(a5)
4:	move.l a4,a0
	.word _DisposeHandle

	| a handle: its address is below 16 MiB; HLock sets bit 7 of the master pointer's high byte
	moveq #64,d0
	.word _NewHandle
	move.l a0,a2
	move.l a2,d0
	swap d0
	move.w d0,G_RECORD + R_H_HIGH(a5)
	move.l a2,a0
	.word _HLock
	moveq #0,d0
	move.b (a2),d0				| the high byte of the master pointer
	move.w d0,G_RECORD + R_MASTER_LOCK(a5)
	move.l a2,a0
	.word _HGetState
	and.w #0xFF,d0
	move.w d0,G_RECORD + R_HSTATE_LOCK(a5)

	| BSET #6 on the master pointer: the purgeable bit, which HGetState reports
	bset #6,(a2)
	move.l a2,a0
	.word _HGetState
	and.w #0xFF,d0
	move.w d0,G_RECORD + R_HSTATE_BSET(a5)
	| BCLR #7: the lock bit
	bclr #7,(a2)
	move.l a2,a0
	.word _HGetState
	and.w #0xFF,d0
	move.w d0,G_RECORD + R_HSTATE_BCLR(a5)

	| the dereferenced handle has the flag byte (purgeable) in its high byte; the 68000 ignores it
	move.l (a2),a1
	move.l #0x12345678,(a1)
	move.l (a1),G_RECORD + R_DEREF(a5)
	| and the Toolbox ignores it too: BlockMove from that pointer into a nonrelocatable block
	moveq #16,d0
	.word _NewPtr
	move.l a0,a3
	move.l (a2),a0
	move.l a3,a1
	moveq #4,d0
	.word _BlockMove
	move.l (a3),G_RECORD + R_BLOCKMOVE(a5)
	move.l a3,a0
	.word _GetPtrSize
	move.w d0,G_RECORD + R_PTRSIZE(a5)
	move.l #0xFF123456,d0
	.word _StripAddress
	move.l d0,G_RECORD + R_STRIP(a5)

	| SetHandleSize grows the (unlocked, purgeable) handle and keeps its bytes
	move.l a2,a0
	move.l #4000,d0
	.word _SetHandleSize
	move.l (a2),a1
	move.l (a1),G_RECORD + R_GROW(a5)

	| a resource through its handle: the master pointer has the resource bit
	subq.l #4,sp
	move.l #0x54455354,-(sp)		| 'TEST'
	move.w #128,-(sp)
	.word _GetResource
	move.l (sp)+,a2
	move.l a2,d0
	beq done
	move.l (a2),a1
	move.l (a1),G_RECORD + R_RES_DATA(a5)
	move.l a2,a0
	.word _HGetState
	and.w #0x20,d0
	move.w d0,G_RECORD + R_RES_STATE(a5)
	move.l a2,a0
	.word _GetHandleSize
	move.w d0,G_RECORD + R_RES_SIZE(a5)

	| a resource got with SetResLoad(false) has an empty handle: getting it succeeds, so MemErr is noErr whatever failed before
	.word _NewEmptyHandle
	.word _GetHandleSize		| leaves nilHandleErr in MemErr
	clr.w -(sp)
	.word _SetResLoad
	clr.l -(sp)
	move.l #0x54455354,-(sp)	| 'TEST'
	move.w #129,-(sp)
	.word _Get1Resource
	move.l (sp)+,a2
	move.w 0x220,G_RECORD + R_EMPTY_MEMERR(a5)
	move.b #1,-(sp)
	.word _SetResLoad
done:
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
result_name:	.byte 12
	.ascii "MEM24.result"
