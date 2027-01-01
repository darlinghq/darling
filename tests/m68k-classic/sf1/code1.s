| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the Standard File fixture: a pure 68k application that asks the user for files through the Standard File Package (_Pack3),
| and writes what the package answered to the file "SF1.result" before each dialog (so that a harness knows which dialog to answer) and at
| the end. The dialogs, in order:
|   1 StandardPutFile("Save as:", "sf1draft", &reply)         the user types a name and accepts
|   2 StandardGetFile(filter1, 1, {'TEXT'}, &reply)           the user chooses the one file the filter and the type list leave
|   3 SFGetFile(where, prompt, NIL, -1, types, hook1, &reply) the user cancels; the hook sees its first and last call and the Cancel item
|   4 SFPutFile(where, "Name:", "second", NIL, &reply)        the user accepts the proposed name
|   5 SFPutFile(where, "Name:", "hooked1", hook2, &reply)       the hook reads the text of the name item (putName) on its first call; the user accepts
| filter1 (FileFilterProc) hides the names that start with "h" and records what it sees of the others.
	.include "sf1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w G_FCALLS(a5)
	clr.w G_FSEEN(a5)
	clr.w G_FATTR(a5)
	clr.w G_HOOK(a5)
	clr.w G_HOOK2(a5)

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

	| 1: StandardPutFile(prompt, defaultName, @reply)
	move.w #1,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr clear_std
	pea prompt1(pc)
	pea name1(pc)
	pea G_STD(a5)
	move.w #SEL_STDPUT,-(sp)
	.word _Pack3
	move.b G_STD(a5),d0
	andi.w #1,d0
	move.w d0,G_RECORD + R_PUT_GOOD(a5)
	move.b G_STD + 1(a5),d0
	andi.w #1,d0
	move.w d0,G_RECORD + R_PUT_REPL(a5)
	lea G_STD + 6 + 6(a5),a0	| sfFile.name
	lea G_RECORD + R_PUT_NAME(a5),a1
	bsr copy_name
	move.w G_STD + 6(a5),G_RECORD + R_PUT_VREF(a5)
	move.l G_STD + 6 + 2(a5),G_RECORD + R_PUT_PARID(a5)

	| 2: StandardGetFile(filter1, 1, types, @reply)
	move.w #2,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr clear_std
	pea filter1(pc)
	move.w #1,-(sp)
	pea G_TYPES(a5)
	pea G_STD(a5)
	move.w #SEL_STDGET,-(sp)
	.word _Pack3
	move.b G_STD(a5),d0
	andi.w #1,d0
	move.w d0,G_RECORD + R_GET_GOOD(a5)
	move.l G_STD + 2(a5),G_RECORD + R_GET_TYPE(a5)
	lea G_STD + 6 + 6(a5),a0
	lea G_RECORD + R_GET_NAME(a5),a1
	bsr copy_name
	move.b G_STD + 80(a5),d0
	andi.w #1,d0
	move.w d0,G_RECORD + R_GET_ISFOLDER(a5)
	move.w G_STD + 6(a5),G_RECORD + R_GET_VREF(a5)
	move.l G_STD + 6 + 2(a5),G_RECORD + R_GET_PARID(a5)
	move.w G_FCALLS(a5),G_RECORD + R_FCALLS(a5)
	move.w G_FSEEN(a5),G_RECORD + R_FSEEN(a5)
	move.l G_FSIZE(a5),G_RECORD + R_FSIZE(a5)
	move.w G_FATTR(a5),G_RECORD + R_FATTR(a5)
	move.w G_FVREF(a5),G_RECORD + R_FVREF(a5)

	| 3: SFGetFile(where, prompt, NIL, -1, types, hook1, @reply)
	move.w #3,G_RECORD + R_STEP(a5)
	bsr write_result
	clr.w G_HOOK(a5)
	bsr clear_sfr
	move.l #0x00500060,-(sp)
	pea prompt3(pc)
	clr.l -(sp)
	move.w #-1,-(sp)
	pea G_TYPES(a5)
	pea hook1(pc)
	pea G_SFR(a5)
	move.w #SEL_SFGETFILE,-(sp)
	.word _Pack3
	move.b G_SFR(a5),d0
	andi.w #1,d0
	move.w d0,G_RECORD + R_SF_GOOD(a5)
	move.w G_HOOK(a5),G_RECORD + R_HOOK(a5)

	| 4: SFPutFile(where, prompt, origName, NIL, @reply)
	move.w #4,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr clear_sfr
	move.l #0x00500060,-(sp)
	pea prompt4(pc)
	pea name4(pc)
	clr.l -(sp)
	pea G_SFR(a5)
	move.w #SEL_SFPUTFILE,-(sp)
	.word _Pack3
	move.b G_SFR(a5),d0
	andi.w #1,d0
	move.w d0,G_RECORD + R_SFP_GOOD(a5)
	lea G_SFR + 10(a5),a0		| fName
	lea G_RECORD + R_SFP_NAME(a5),a1
	bsr copy_name
	move.w G_SFR + 6(a5),G_RECORD + R_SFP_VREF(a5)
	move.w G_SFR + 8(a5),G_RECORD + R_SFP_VERS(a5)
	move.l 0x398.w,G_RECORD + R_CURDIR(a5)
	move.w 0x214.w,G_RECORD + R_SFDISK(a5)
	| 5: SFPutFile(where, prompt, origName, hook2, @reply)
	move.w #5,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr clear_sfr
	move.l #0x00500060,-(sp)
	pea prompt4(pc)
	pea name5(pc)
	pea hook2(pc)
	pea G_SFR(a5)
	move.w #SEL_SFPUTFILE,-(sp)
	.word _Pack3
	move.w G_HOOK2(a5),G_RECORD + R_HOOK2(a5)
	lea G_HNAME(a5),a0
	lea G_RECORD + R_HNAME(a5),a1
	bsr copy_name
	move.b G_SFR(a5),d0
	andi.w #1,d0
	move.w d0,G_RECORD + R_SFP2_GOOD(a5)
	lea G_SFR + 10(a5),a0
	lea G_RECORD + R_SFP2_NAME(a5),a1
	bsr copy_name
	move.w #6,G_RECORD + R_STEP(a5)
	bsr write_result
	.word _ExitToShell

clear_std:
	lea G_STD(a5),a0
	moveq #88 / 4 - 1,d0
1:	move.l #0x7F7F7F7F,(a0)+
	dbra d0,1b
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

| FUNCTION filter1(pb: CInfoPBPtr): BOOLEAN. On entry: the return address, pb, the result space. TRUE hides the file.
filter1:
	move.l 4(sp),a0			| pb
	addq.w #1,G_FCALLS(a5)
	move.w CI_VREF(a0),G_FVREF(a5)
	moveq #0,d1
	move.b CI_ATTRIB(a0),d1
	or.w d1,G_FATTR(a5)
	move.l IO_NAMEPTR(a0),a1
	moveq #0,d0
	move.b 1(a1),d0			| the first character of the name
	clr.b 8(sp)			| FALSE: shown
	cmp.b #'a',d0
	bne 1f
	or.w #1,G_FSEEN(a5)
	move.l CI_LGLEN(a0),G_FSIZE(a5)
	bra 9f
1:	cmp.b #'b',d0
	bne 2f
	or.w #4,G_FSEEN(a5)
	bra 9f
2:	cmp.b #'h',d0
	bne 9f
	or.w #2,G_FSEEN(a5)
	move.b #1,8(sp)			| TRUE: hidden
9:	move.l (sp)+,a0
	addq.l #4,sp
	jmp (a0)

| FUNCTION hook1(item: INTEGER; theDialog: DialogPtr): INTEGER. On entry: the return address, theDialog, item, the result space.
hook1:
	move.w 8(sp),d0			| item
	cmp.w #-1,d0
	bne 1f
	or.w #1,G_HOOK(a5)
	bra 3f
1:	cmp.w #-2,d0
	bne 2f
	or.w #2,G_HOOK(a5)
	bra 3f
2:	cmp.w #3,d0			| getCancel, the item of the Cancel button
	bne 4f
	or.w #8,G_HOOK(a5)
	bra 3f
4:	or.w #4,G_HOOK(a5)
3:	move.w d0,10(sp)		| the item, as the package gets it back
	move.l (sp)+,a0
	addq.l #6,sp
	jmp (a0)

| FUNCTION hook2(item: INTEGER; theDialog: DialogPtr): INTEGER of SFPutFile. On the first call (-1) it reads the text of the name item
| (putName, 7) with GetDItem and GetIText, as a program that looks at what the user will save under does; item 1 is Save.
hook2:
	move.w 8(sp),d0			| item
	cmp.w #-1,d0
	bne 2f
	or.w #1,G_HOOK2(a5)
	move.l 4(sp),-(sp)		| GetDItem(theDialog, 7, @type, @handle, @box)
	move.w #7,-(sp)
	pea G_HTYPE(a5)
	pea G_HITEM(a5)
	pea G_HBOX(a5)
	.word _GetDItem
	move.l G_HITEM(a5),-(sp)	| GetIText(handle, @text)
	pea G_HNAME(a5)
	.word _GetIText
	or.w #8,G_HOOK2(a5)
	bra 4f
2:	cmp.w #-2,d0
	bne 3f
	or.w #2,G_HOOK2(a5)
	bra 4f
3:	cmp.w #1,d0
	bne 4f
	or.w #4,G_HOOK2(a5)
4:	move.w d0,10(sp)		| the item, as the package gets it back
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

	.even
result_name:	.byte 10
	.ascii "SF1.result"
	.even
prompt1:	.byte 8
	.ascii "Save as:"
	.even
name1:	.byte 8
	.ascii "sf1draft"
	.even
prompt3:	.byte 7
	.ascii "Ignored"
	.even
prompt4:	.byte 5
	.ascii "Name:"
	.even
name4:	.byte 6
	.ascii "second"
	.even
name5:	.byte 7
	.ascii "hooked1"
	.even
