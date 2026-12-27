| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Desk-accessory fixture with a window, menu and a dCtlStorage result record.
	.text
	.word 0x7000              | dNeedTime | dNeedGoodBye | dNeedLock
	.word 6                   | dCtlDelay
	.word 0x016A              | mouseDown, keyDown, autoKey, update, activate
	.word -200                | unique menu ID
	.word open_entry
	.word prime_entry
	.word control_entry
	.word status_entry
	.word close_entry
	.byte 13,0
	.ascii "Desk Fixture"
	.even

| dCtlStorage is a handle whose data starts with 'DAF1'. A test can read the counters and last inputs while the driver is open.
	.set R_MAGIC, 0
	.set R_EVENTS, 4
	.set R_RUNS, 6
	.set R_CURSORS, 8
	.set R_MENUS, 10
	.set R_GOODBYES, 12
	.set R_CLOSES, 14
	.set R_LAST_EVENT, 16
	.set R_LAST_MENU, 18
	.set R_MENU_HANDLE, 22
	.set RESULT_SIZE, 26

open_entry:
	move.l a1,a4
	lea results(pc),a0
	lea results_handle(pc),a1
	move.l a0,(a1)
	move.l a1,20(a4)          | dCtlStorage
	lea results(pc),a0
	move.l #0x44414631,(a0)   | 'DAF1'
	lea 4(a0),a0
	moveq #(RESULT_SIZE-4)/2-1,d0
0:	clr.w (a0)+
	dbra d0,0b

	clr.l -(sp)
	move.w #-200,-(sp)
	pea menu_title(pc)
	.word 0xA931              | NewMenu
	move.l (sp)+,a0
	lea results(pc),a1
	move.l a0,R_MENU_HANDLE(a1)
	beq 1f
	move.l a0,-(sp)
	pea menu_items(pc)
	.word 0xA933              | AppendMenu
	move.l results+R_MENU_HANDLE(pc),-(sp)
	clr.w -(sp)
	.word 0xA935              | InsertMenu

1:
	clr.l -(sp)               | result slot
	clr.l -(sp)               | wStorage
	pea bounds(pc)
	pea title(pc)
	clr.b -(sp)               | invisible: OpenDeskAcc displays it
	move.w #0,-(sp)           | documentProc
	move.l #-1,-(sp)          | in front
	move.b #1,-(sp)           | go-away box
	clr.l -(sp)
	.word 0xA913              | NewWindow
	move.l (sp)+,a0
	move.l a0,30(a4)          | dCtlWindow
	beq 2f
	move.w 24(a4),108(a0)     | windowKind = dCtlRefNum
2:	moveq #0,d0
	rts

prime_entry:
status_entry:
	moveq #0,d0
	rts

control_entry:
	move.w 26(a0),d0
	cmp.w #64,d0              | accEvent: csParam is EventRecord *
	beq event
	cmp.w #65,d0
	beq run
	cmp.w #66,d0
	beq cursor
	cmp.w #67,d0
	beq menu
	cmp.w #-1,d0
	beq goodbye
	moveq #0,d0
	bra io_done

event:
	lea results(pc),a3
	addq.w #1,R_EVENTS(a3)
	move.l 28(a0),a2
	move.w (a2),R_LAST_EVENT(a3)
	cmp.w #8,(a2)             | activate event owns/restores the menu bar
	bne 1f
	btst #0,15(a2)            | activeFlag in modifiers
	beq 0f
	move.w #-200,0x0A20
	bra 1f
0:	clr.w 0x0A20
1:	moveq #0,d0
	bra io_done

run:
	lea results(pc),a1
	addq.w #1,R_RUNS(a1)
	moveq #0,d0
	bra io_done

cursor:
	lea results(pc),a1
	addq.w #1,R_CURSORS(a1)
	moveq #0,d0
	bra io_done

menu:
	lea results(pc),a1
	addq.w #1,R_MENUS(a1)
	move.l 28(a0),R_LAST_MENU(a1)
	moveq #0,d0
	bra io_done

goodbye:
	lea results(pc),a1
	addq.w #1,R_GOODBYES(a1)
	.word 0xA856              | ObscureCursor: shows in DARLING_M68K_TRACE=traps that goodBye came
	moveq #0,d0
	bra io_done

io_done:
	move.l 0x8FC,-(sp)        | a control routine ends through JIODone
	rts

close_entry:
	move.l a1,a4
	lea results(pc),a2
	addq.w #1,R_CLOSES(a2)
	move.w #-200,-(sp)
	.word 0xA936              | DeleteMenu
	move.l results+R_MENU_HANDLE(pc),d0
	beq 1f
	move.l d0,-(sp)
	.word 0xA932              | DisposeMenu
	clr.l R_MENU_HANDLE(a2)
1:
	bsr dispose_window
	moveq #0,d0
	rts

dispose_window:
	move.l 30(a4),d0
	beq 1f
	move.l d0,-(sp)
	.word 0xA914              | DisposeWindow
	clr.l 30(a4)
1:	rts

results_handle:
	.long 0
results:
	.space RESULT_SIZE
bounds:
	.word 60,80,240,400
title:
	.byte 12
	.ascii "Desk Fixture"
	.even
menu_title:
	.byte 7
	.ascii "Fixture"
	.even
menu_items:
	.byte 11
	.ascii "Count;Clear"
	.even
