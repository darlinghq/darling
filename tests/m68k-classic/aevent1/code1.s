| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the aevent1 fixture: what a program of the System 7 style does at its start. It asks Gestalt for the Apple Event Manager,
| installs handlers for two of the required Apple events (those of 'oapp' and 'quit' when built with OAPP_HANDLER=1, those of 'odoc' and
| 'quit' with 0), waits for the high-level event of its launch and gives it to AEProcessAppleEvent. Writes "AEVENT1.result", then
| _ExitToShell.
	.include "aevent1.inc"
	.text
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	move.l #0x65766e74,d0		| 'evnt'
	.word _Gestalt
	move.w d0,G_RECORD + R_GESTALT_ERR(a5)
	move.l a0,G_RECORD + R_RESPONSE(a5)

	.if OAPP_HANDLER
	move.l #0x6f617070,d3		| 'oapp'
	.else
	move.l #0x6f646f63,d3		| 'odoc'
	.endif
	bsr install
	move.l #0x71756974,d3		| 'quit'
	bsr install
| Two seconds of start-up work that looks at the mouse before the first event call: the launch's Apple event has arrived by then, and
| no handler may have run.
	subq.l #4,sp
	.word _TickCount
	move.l (sp)+,d5
	add.l #120,d5
busy:
	subq.l #2,sp
	.word _Button
	addq.l #2,sp
	subq.l #4,sp
	.word _TickCount
	cmp.l (sp)+,d5
	bhi busy
	move.w G_RECORD + R_CALLS(a5),G_RECORD + R_EARLY(a5)

	moveq #100,d4
wait:
	subq.l #2,sp
	move.w #-1,-(sp)		| everyEvent
	pea G_EVENT(a5)
	move.l #6,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	addq.l #2,sp
	cmp.w #HIGH_LEVEL_EVENT,G_EVENT(a5)
	dbeq d4,wait
	bne write

	move.l G_EVENT + 2(a5),G_RECORD + R_CLASS(a5)
	move.l G_EVENT + 10(a5),G_RECORD + R_ID(a5)
	subq.l #2,sp
	pea G_EVENT(a5)
	move.w #SEL_PROCESS_EVENT,d0
	.word _Pack8
	move.w (sp)+,G_RECORD + R_PROCESS_ERR(a5)

write:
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

| AEInstallEventHandler('aevt', D3, handler, 0, false)
install:
	subq.l #2,sp
	move.l #0x61657674,-(sp)	| 'aevt'
	move.l d3,-(sp)
	pea handler(pc)
	clr.l -(sp)
	clr.b -(sp)
	move.w #SEL_INSTALL_HANDLER,d0
	.word _Pack8
	move.w (sp)+,d0
	or.w d0,G_RECORD + R_INSTALL_ERR(a5)
	rts

| FUNCTION handler(VAR theAppleEvent, reply: AppleEvent; handlerRefcon: LongInt): OSErr
handler:
	addq.w #1,G_RECORD + R_CALLS(a5)
	clr.w 16(sp)
	movea.l (sp)+,a0
	lea 12(sp),sp
	jmp (a0)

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
	.ascii "AEVENT1.result"
