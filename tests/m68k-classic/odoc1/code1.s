| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the odoc1 fixture: a program that is aware of high-level events installs a handler for "open documents", asks for each
| document of the event as a file specification, opens it and reads its first bytes. It writes "ODOC1.result" after every such event and
| ends after EVENTS of them (or when none arrives any more).
	.include "odoc1.inc"
	.text
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	subq.l #2,sp			| AEInstallEventHandler('aevt', 'odoc', handler, 0, false)
	move.l #0x61657674,-(sp)
	move.l #0x6f646f63,-(sp)
	pea handler(pc)
	clr.l -(sp)
	clr.b -(sp)
	move.w #SEL_INSTALL_HANDLER,d0
	.word _Pack8
	move.w (sp)+,d0
	bne finish

	subq.l #2,sp			| AEInstallEventHandler('aevt', 'oapp', oapp, 0, false)
	move.l #0x61657674,-(sp)
	move.l #0x6f617070,-(sp)
	pea oapp(pc)
	clr.l -(sp)
	clr.b -(sp)
	move.w #SEL_INSTALL_HANDLER,d0
	.word _Pack8
	move.w (sp)+,d0
	bne finish

	move.w #600,d4			| waits of one second
wait:
	subq.l #2,sp
	move.w #-1,-(sp)		| everyEvent
	pea G_EVENT(a5)
	move.l #60,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	addq.l #2,sp
	cmp.w #HIGH_LEVEL_EVENT,G_EVENT(a5)
	bne 2f
	subq.l #2,sp
	pea G_EVENT(a5)
	move.w #SEL_PROCESS_EVENT,d0
	.word _Pack8
	addq.l #2,sp
	cmp.w #EVENTS,G_RECORD + R_EVENTS(a5)
	bge finish
2:	dbra d4,wait
finish:
	.word _ExitToShell

| the same for "open application", which a program launched with documents does not get
oapp:
	addq.w #1,G_RECORD + R_OAPP(a5)
	clr.w 16(sp)
	movea.l (sp)+,a0
	lea 12(sp),sp
	jmp (a0)

| FUNCTION handler(VAR theAppleEvent, reply: AppleEvent; handlerRefcon: LongInt): OSErr
handler:
	movem.l d3/a2-a3,-(sp)		| 12 bytes: the arguments are now at 16(sp) refcon, 20(sp) reply, 24(sp) event, result at 28(sp)
	movea.l 24(sp),a3
	addq.w #1,G_RECORD + R_EVENTS(a5)

	subq.l #2,sp			| AEGetParamDesc(theAppleEvent, keyDirectObject, typeAEList, G_LIST)
	move.l a3,-(sp)
	move.l #0x2d2d2d2d,-(sp)
	move.l #0x6c697374,-(sp)
	pea G_LIST(a5)
	move.w #SEL_GET_PARAM_DESC,d0
	.word _Pack8
	move.w (sp)+,d0
	or.w d0,G_RECORD + R_ERR(a5)
	bne done

	subq.l #2,sp			| AECountItems(G_LIST, G_COUNT)
	pea G_LIST(a5)
	pea G_COUNT(a5)
	move.w #SEL_COUNT_ITEMS,d0
	.word _Pack8
	move.w (sp)+,d0
	or.w d0,G_RECORD + R_ERR(a5)
	bne done

	moveq #1,d3
item:
	cmp.l G_COUNT(a5),d3
	bgt done
	move.w G_RECORD + R_ITEMS(a5),d0
	cmp.w #MAX_ITEMS,d0
	bge done
	addq.w #1,G_RECORD + R_ITEMS(a5)
	mulu.w #ITEM_SIZE,d0
	lea G_RECORD + R_FIRST(a5),a2
	adda.w d0,a2			| a2: the item's record

	subq.l #2,sp			| AEGetNthPtr(G_LIST, index, typeFSS, keyword, type, G_SPEC, 70, actual)
	pea G_LIST(a5)
	move.l d3,-(sp)
	move.l #0x66737320,-(sp)
	pea G_KEYWORD(a5)
	pea G_TYPE(a5)
	pea G_SPEC(a5)
	move.l #70,-(sp)
	pea G_ACTUAL(a5)
	move.w #SEL_GET_NTH_PTR,d0
	.word _Pack8
	move.w (sp)+,d0
	move.w d0,I_GET(a2)
	bne next

	lea G_SPEC + 6(a5),a0		| the name of the specification
	lea I_NAME(a2),a1
	moveq #31,d0
3:	move.b (a0)+,(a1)+
	dbra d0,3b

	bsr clear_pb
	lea G_SPEC + 6(a5),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.w G_SPEC(a5),G_PB + IO_VREFNUM(a5)
	move.l G_SPEC + 2(a5),G_PB + IO_DIRID(a5)
	move.b #FS_RD_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	move.w d0,I_OPEN(a2)
	bne next
	lea I_TEXT(a2),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #8,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Read
	lea G_PB(a5),a0
	.word _Close
next:
	addq.l #1,d3
	bra item

done:
	bsr save
	movem.l (sp)+,d3/a2-a3
	clr.w 16(sp)
	movea.l (sp)+,a0
	lea 12(sp),sp
	jmp (a0)

| writes the record to ODOC1.result in the program's folder
save:
	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 1f
	cmp.w #DUP_FN_ERR,d0
	bne 2f
1:	bsr clear_pb
	bsr set_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne 2f
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
2:	rts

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
	.ascii "ODOC1.result"
