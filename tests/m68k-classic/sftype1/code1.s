| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the Standard File type selection fixture: a pure 68k application that calls SFGetFile and SFPutFile twice each, then
| StandardGetFile, and writes the
| replies to the file "SFTYPE1.result" (before each dialog, so that a harness knows which one is up, and at the end). What the user types:
|   1 SFGetFile without a hook: z, a pause longer than twice KeyThresh, h, Return
|   2 SFGetFile with a dialog hook: f (no name starts with it), Return
|   3 SFPutFile: Tab (the list gets the keyboard), h, Return, and Return in the question whether to replace the file
|   4 SFPutFile: Tab, Tab (back to the name field), q, Return
|   5 StandardGetFile (the panel of Navigation Services): h, Return
	.include "sftype1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w G_HOOK(a5)
	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	| the type list: 'TEXT'
	lea G_TYPES(a5),a0
	move.l #0x54455854,(a0)+
	clr.l (a0)+
	clr.l (a0)+
	clr.l (a0)+

	| 1: SFGetFile(where, prompt, NIL, -1, types, NIL, @reply)
	move.w #1,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr clear_sfr
	move.l #0x00500060,-(sp)
	pea prompt1(pc)
	clr.l -(sp)
	move.w #-1,-(sp)
	pea G_TYPES(a5)
	clr.l -(sp)
	pea G_SFR(a5)
	move.w #SEL_SFGETFILE,-(sp)
	.word _Pack3
	move.b G_SFR(a5),d0
	andi.w #1,d0
	move.w d0,G_RECORD + R_GOOD1(a5)
	lea G_SFR + 10(a5),a0		| fName
	lea G_RECORD + R_NAME1(a5),a1
	bsr copy_name

	| 2: SFGetFile(where, prompt, NIL, -1, types, hook, @reply)
	move.w #2,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr clear_sfr
	move.l #0x00500060,-(sp)
	pea prompt1(pc)
	clr.l -(sp)
	move.w #-1,-(sp)
	pea G_TYPES(a5)
	pea hook1(pc)
	pea G_SFR(a5)
	move.w #SEL_SFGETFILE,-(sp)
	.word _Pack3
	move.b G_SFR(a5),d0
	andi.w #1,d0
	move.w d0,G_RECORD + R_GOOD2(a5)
	lea G_SFR + 10(a5),a0		| fName
	lea G_RECORD + R_NAME2(a5),a1
	bsr copy_name

	| 3: SFPutFile(where, prompt, 'orig', NIL, @reply)
	move.w #3,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr clear_sfr
	move.l #0x00500060,-(sp)
	pea prompt1(pc)
	pea orig_name(pc)
	clr.l -(sp)
	pea G_SFR(a5)
	move.w #SEL_SFPUTFILE,-(sp)
	.word _Pack3
	move.b G_SFR(a5),d0
	andi.w #1,d0
	move.w d0,G_RECORD + R_GOOD3(a5)
	lea G_SFR + 10(a5),a0
	lea G_RECORD + R_NAME3(a5),a1
	bsr copy_name

	| 4: SFPutFile(where, prompt, 'orig', NIL, @reply)
	move.w #4,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr clear_sfr
	move.l #0x00500060,-(sp)
	pea prompt1(pc)
	pea orig_name(pc)
	clr.l -(sp)
	pea G_SFR(a5)
	move.w #SEL_SFPUTFILE,-(sp)
	.word _Pack3
	move.b G_SFR(a5),d0
	andi.w #1,d0
	move.w d0,G_RECORD + R_GOOD4(a5)
	lea G_SFR + 10(a5),a0
	lea G_RECORD + R_NAME4(a5),a1
	bsr copy_name

	move.w G_HOOK(a5),G_RECORD + R_HOOK(a5)

	| 5: StandardGetFile(NIL, -1, types, @reply)
	move.w #5,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr clear_sfr
	clr.l -(sp)
	move.w #-1,-(sp)
	pea G_TYPES(a5)
	pea G_SFR(a5)
	move.w #SEL_STDGET,-(sp)
	.word _Pack3
	move.b G_SFR(a5),d0
	andi.w #1,d0
	move.w d0,G_RECORD + R_GOOD5(a5)
	lea G_SFR + 12(a5),a0		| sfFile.name
	lea G_RECORD + R_NAME5(a5),a1
	bsr copy_name

	move.w #6,G_RECORD + R_STEP(a5)
	bsr write_result
	.word _ExitToShell

| FUNCTION hook1(item: INTEGER; theDialog: DialogPtr): INTEGER. On entry: the return address, theDialog, item, the result space.
hook1:
	move.w 8(sp),d0			| item
	cmp.w #HOOK_CHAR_F,d0
	bne 1f
	or.w #1,G_HOOK(a5)
1:	move.w d0,10(sp)		| the item, as the package gets it back
	move.l (sp)+,a0
	addq.l #6,sp
	jmp (a0)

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

clear_sfr:
	lea G_SFR(a5),a0
	moveq #72 / 4 - 1,d0
1:	move.l #0x7F7F7F7F,(a0)+
	dbra d0,1b
	move.w #0x7F7F,(a0)
	rts

| copy_name: the Pascal string at a0 (at most 31 characters) to a1, in 32 bytes
copy_name:
	moveq #0,d0
	move.b (a0),d0
	cmp.b #31,d0
	bls 1f
	moveq #31,d0
1:	move.b d0,(a1)+
	addq.l #1,a0
	bra 3f
2:	move.b (a0)+,(a1)+
3:	dbra d0,2b
	rts

	.even
result_name:	.byte 14
	.ascii "SFTYPE1.result"
	.even
prompt1:	.byte 7
	.ascii "Ignored"
	.even
orig_name:	.byte 4
	.ascii "orig"
	.even
