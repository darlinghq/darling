| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the rsrchook1 fixture: main. Patches the Resource Manager's check-load vector ($A0FC) with a routine of its own and gets
| resources through it: the routine is entered with A2 at the reference of the resource in the map of the file and A4 at the handle of the map,
| as a Mac's Resource Manager does (the routine of a program that keeps its resources packed reads the bytes from the file itself, with a Read call
| on the file reference number of the map, at the offset of the data in the map's first long plus the offset in the reference), gives an empty
| handle a block with ReallocateHandle and leaves the handle in the reference. It also runs for the segment that _LoadSeg gets and for LoadResource
| of an empty handle, and not for a look-up with ResLoad off. Writes what it found (see rsrchook1.inc) to the file "RSRCHOOK1.result", then
| calls _ExitToShell.
	.include "rsrchook1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.l G_CALLS(a5)
	move.w #0xFC,d0			| the old vector, to chain to
	.word _GetOSTrapAddress
	move.l a0,G_OLD(a5)
	lea hook(pc),a0
	move.w #0xFC,d0
	.word _SetOSTrapAddress

	clr.l -(sp)			| 'TEST' 128: the hook calls the default routine and changes the resource in place
	move.l #0x54455354,-(sp)
	move.w #128,-(sp)
	.word _GetResource
	move.l (sp)+,a0
	move.l (a0),a1
	move.b (a1),G_RECORD + R_B128(a5)

	clr.l -(sp)			| 129: the hook reads the packed bytes from the file and unpacks them into the handle
	move.l #0x54455354,-(sp)
	move.w #129,-(sp)
	.word _GetResource
	move.l (sp)+,a0
	move.l (a0),a1
	move.l (a1),G_RECORD + R_UNPACKED(a5)

	clr.l -(sp)			| 130: the hook chains to the default routine
	move.l #0x54455354,-(sp)
	move.w #130,-(sp)
	.word _GetResource
	move.l (sp)+,a0
	move.l (a0),a1
	move.b (a1),G_RECORD + R_B130(a5)

	clr.w -(sp)			| SetResLoad(false): 131 is looked up and the hook does not run
	.word _SetResLoad
	move.l G_CALLS(a5),d6
	clr.l -(sp)
	move.l #0x54455354,-(sp)
	move.w #131,-(sp)
	.word _GetResource
	move.l (sp)+,a4
	move.l G_CALLS(a5),d0
	sub.l d6,d0
	move.w d0,G_RECORD + R_NOLOAD_CALLS(a5)
	tst.l (a4)
	bne 2f
	move.b #1,G_RECORD + R_NOLOAD_EMPTY(a5)
2:	move.w #0x0100,-(sp)		| SetResLoad(true)
	.word _SetResLoad
	move.l G_CALLS(a5),d6
	move.l a4,-(sp)			| LoadResource of the empty handle: the hook chains to the default routine
	.word _LoadResource
	move.l G_CALLS(a5),d0
	sub.l d6,d0
	move.w d0,G_RECORD + R_LOAD_CALLS(a5)
	move.l (a4),d0
	beq 3f
	move.l d0,a1
	move.b (a1),G_RECORD + R_LOAD_B(a5)
3:
	jsr 42(a5)			| the routine of segment 2 (the entry is 8 bytes at A5+40: its offset word, then the code that calls _LoadSeg), which the hook unpacks as _LoadSeg gets it
	move.l d0,G_RECORD + R_SEG(a5)
	move.l G_CALLS(a5),G_RECORD + R_CALLS(a5)

	| the Toolbox's own loads run the routine too (not for a 24-bit application, whose handles are its zone's: build.sh)
	pea G_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	clr.l -(sp)
	.word _InitDialogs
	move.l G_CALLS(a5),d6
	clr.l -(sp)
	move.w #202,-(sp)
	.word _GetPicture
	move.l (sp)+,a0
	move.l (a0),a0
	move.l 2(a0),G_RECORD + R_PICT(a5)
	move.l 6(a0),G_RECORD + R_PICT + 4(a5)
	clr.l -(sp)
	move.w #201,-(sp)
	.word _GetIcon
	move.l (sp)+,a0
	move.l (a0),a0
	move.l (a0),G_RECORD + R_ICON(a5)
	clr.l -(sp)
	move.w #203,-(sp)
	.word _GetCIcon
	move.l (sp)+,a0
	move.l (a0),a0
	move.l 6(a0),G_RECORD + R_CICN(a5)
	move.l 10(a0),G_RECORD + R_CICN + 4(a5)
	clr.l -(sp)
	move.w #201,-(sp)
	.word _GetMenu
	move.l (sp)+,a4
	clr.w -(sp)
	move.l a4,-(sp)
	.word _CountMItems
	move.w (sp)+,G_RECORD + R_MENU(a5)
	clr.l -(sp)			| the result
	move.w #204,-(sp)
	clr.l -(sp)			| no storage
	move.l #-1,-(sp)		| in front
	.word _GetNewDialog
	move.l (sp)+,d5
	beq 4f
	move.l d5,-(sp)
	move.w #1,-(sp)
	pea G_DTYPE(a5)
	pea G_DITEM(a5)
	pea G_DBOX(a5)
	.word _GetDItem
	move.l G_DBOX(a5),G_RECORD + R_DBOX(a5)
	move.l G_DBOX + 4(a5),G_RECORD + R_DBOX + 4(a5)
4:	move.l G_CALLS(a5),d0
	sub.l d6,d0
	move.w d0,G_RECORD + R_TOOL_CALLS(a5)

	| Loads that run the routine while a VBL task runs on its own thread. The task changes CurMap (which the engine hands to the Resource
	| Manager at its next trap) and makes a trap, so that both threads want the Resource Manager and the engine at once: neither may wait
	| for the one while it holds the other. It ends after STRESS_TICKS ticks.
	lea G_VBL(a5),a0
	move.w #1,4(a0)			| qType vType
	lea vbl_task(pc),a1
	move.l a1,6(a0)
	move.w #1,10(a0)		| vblCount: every tick
	clr.w 12(a0)
	.word _VInstall
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d6
	add.l #STRESS_TICKS,d6
5:	clr.l -(sp)
	move.w #202,-(sp)
	.word _GetPicture
	move.l (sp)+,d0
	beq 6f
	move.l d0,-(sp)
	.word _ReleaseResource
6:	clr.l -(sp)
	.word _TickCount
	cmp.l (sp)+,d6
	bhi 5b
	lea G_VBL(a5),a0
	.word _VRemove

	| the resource is gone when the routine returns: no handle and resNotFound
	clr.l -(sp)
	move.w #205,-(sp)
	.word _GetPicture
	move.l (sp)+,G_RECORD + R_RELEASED(a5)
	clr.w -(sp)
	.word _ResError
	move.w (sp)+,G_RECORD + R_RELEASED_ERR(a5)
	clr.l -(sp)			| this one closes the application's resource file: nothing after it gets a resource
	move.w #206,-(sp)
	.word _GetPicture
	move.l (sp)+,G_RECORD + R_CLOSED(a5)
	clr.w -(sp)
	.word _ResError
	move.w (sp)+,G_RECORD + R_CLOSED_ERR(a5)

	| the result file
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

| The VBL task: A0 is its record. It may run with any A5, so it uses only the stack and low memory.
vbl_task:
	move.l a0,-(sp)
	move.w CURMAP.w,-(sp)
	clr.w CURMAP.w			| the System file
	clr.l -(sp)
	.word _TickCount
	addq.l #4,sp
	move.w (sp)+,CURMAP.w
	clr.l -(sp)
	.word _TickCount
	addq.l #4,sp
	move.l (sp)+,a0
	move.w #1,10(a0)
	rts

| The routine in the $A0FC vector: A2 is the reference of the resource in the map (the ID at 0, the attribute byte at 4 and the 3-byte offset of
| the data in the file after it, the handle at 8), A4 is the handle of the map (the offset of the data in its first long, the file reference
| number at 20). It leaves the handle in 8(A2) and in A0.
hook:
	addq.l #1,G_CALLS(a5)
	move.w (a2),d0
	cmp.w #2,d0
	beq segment_hook
	cmp.w #205,d0
	beq release_hook
	cmp.w #206,d0
	beq close_hook
	cmp.w #200,d0			| the Toolbox's resources are packed as the segment is
	bge segment_hook
	cmp.w #128,d0
	beq hook128
	cmp.w #129,d0
	beq hook129
chain:
	move.l G_OLD(a5),a1
	jmp (a1)

release_hook:
	move.l a0,-(sp)
	.word _ReleaseResource
	sub.l a0,a0
	rts

close_hook:
	move.w CURAPREFNUM.w,-(sp)
	.word _CloseResFile
	sub.l a0,a0
	rts

hook128:
	move.l G_OLD(a5),a1		| the default routine loads the resource and gives the handle in A0
	jsr (a1)
	move.l (a0),a1
	move.b #0x5A,(a1)		| 'Z'
	rts

hook129:
	movem.l d2-d4/a3,-(sp)
	link a6,#FRAME
	move.l (a4),a1
	move.b 4(a2),G_RECORD + R_ATTR(a5)
	move.w (a2),G_RECORD + R_ID(a5)
	move.l (a1),G_RECORD + R_DATAOFF(a5)
	bsr data_position		| d1: the position of the data in the file, after its length
	moveq #4,d2
	lea -8(a6),a3
	bsr read_at
	tst.w d0
	bne hook_fail
	move.l -8(a6),G_RECORD + R_RAW(a5)
	move.l 8(a2),a0			| the empty handle gets a block
	moveq #4,d0
	.word _ReallocateHandle
	tst.w d0
	bne hook_fail
	move.l 8(a2),a0
	move.l (a0),a1
	lea -8(a6),a3
	moveq #3,d2
1:	move.b (a3)+,d0			| each byte one more
	addq.b #1,d0
	move.b d0,(a1)+
	dbra d2,1b
	move.l 8(a2),a0
	unlk a6
	movem.l (sp)+,d2-d4/a3
	rts

segment_hook:
	movem.l d2-d4/a3,-(sp)
	link a6,#FRAME
	bsr data_position
	subq.l #4,d1			| the length is where the data position is not: 4 bytes before it
	moveq #4,d2
	lea -8(a6),a3
	bsr read_at
	tst.w d0
	bne hook_fail
	move.l -8(a6),d4		| the length of the resource data
	move.l 8(a2),a0
	move.l d4,d0
	.word _ReallocateHandle
	tst.w d0
	bne hook_fail
	bsr data_position
	move.l d4,d2
	move.l 8(a2),a0
	move.l (a0),a3
	bsr read_at			| the bytes go into the handle's block
	tst.w d0
	bne hook_fail
	move.l 8(a2),a0
	move.l (a0),a1
	move.l d4,d2
	subq.l #1,d2
2:	not.b (a1)+			| every bit flipped back
	dbra d2,2b
	move.l 8(a2),a0
	unlk a6
	movem.l (sp)+,d2-d4/a3
	rts

hook_fail:
	unlk a6
	movem.l (sp)+,d2-d4/a3
	sub.l a0,a0
	rts

| The position of the data in the file after its length: the offset in the reference plus the map's first long, plus 4.
data_position:
	move.l (a4),a1
	move.l 4(a2),d1
	and.l #0x00FFFFFF,d1
	add.l (a1),d1
	addq.l #4,d1
	rts

| Read d2 bytes at the position d1 of the file of the map (a Read call on the file reference number at offset 20 of the map) into a3;
| the result in d0. The parameter block is in the frame of A6.
read_at:
	lea FRAME(a6),a0
	moveq #PB_SIZE / 4 - 1,d3
1:	clr.l (a0)+
	dbra d3,1b
	lea FRAME(a6),a0
	move.l (a4),a1
	move.w 20(a1),IO_REFNUM(a0)
	move.l a3,IO_BUFFER(a0)
	move.l d2,IO_REQCOUNT(a0)
	move.w #FS_FROM_START,IO_POSMODE(a0)
	move.l d1,IO_POSOFFSET(a0)
	.word _Read
	rts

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
	.ascii "RSRCHOOK1.result"
