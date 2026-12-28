| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the gestalt68k1 fixture: _NewGestalt registers a selector function (A0 its address, D0 the selector), _Gestalt runs it (a
| Pascal function of the selector and the response's address; _Gestalt gives its result in D0 and the response in A0), a second _NewGestalt of the selector is
| gestaltDupSelectorErr (-5552), _ReplaceGestalt swaps the function and gives the old address in A0, replacing a selector nobody
| answers is gestaltUndefSelectorErr (-5551), and a selector of the System can be replaced and not registered (Inside Macintosh: Operating System
| Utilities, Gestalt Manager). Writes "GESTALT68K1.result", then _ExitToShell.
	.include "gestalt68k1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.l G_SEEN(a5)

	lea func1(pc),a0
	move.l a0,G_RECORD + R_FUNC1(a5)
	move.l #0x74737461,d0		| 'tsta'
	.word _NewGestalt
	move.w d0,G_RECORD + R_E_NEW(a5)

	move.l #0x74737461,d0
	move.l #0x11111111,d1
	move.l #0x22222222,d2
	movea.l #0x33333333,a1
	.word _Gestalt
	move.l d1,G_RECORD + R_KEPT_D1(a5)	| an OS trap keeps D1, D2 and A1, whatever the function did to them
	move.l d2,G_RECORD + R_KEPT_D2(a5)
	move.l a1,G_RECORD + R_KEPT_A1(a5)
	move.w d0,G_RECORD + R_E_GET(a5)
	move.l a0,G_RECORD + R_RESPONSE(a5)
	move.l G_SEEN(a5),G_RECORD + R_SEEN(a5)

	lea func2(pc),a0
	move.l #0x74737461,d0
	.word _NewGestalt
	move.w d0,G_RECORD + R_E_DUP(a5)

	lea func2(pc),a0
	move.l #0x74737461,d0
	.word _ReplaceGestalt
	move.w d0,G_RECORD + R_E_REPLACE(a5)
	move.l a0,G_RECORD + R_OLD(a5)
	move.l #0x74737461,d0
	.word _Gestalt
	move.l a0,G_RECORD + R_RESPONSE2(a5)

	lea func2(pc),a0
	move.l #0x74737462,d0		| 'tstb': nobody answers it
	.word _ReplaceGestalt
	move.w d0,G_RECORD + R_E_UNDEF_REPL(a5)
	move.l #0x74737462,d0
	.word _Gestalt
	move.w d0,G_RECORD + R_E_UNDEF_GET(a5)

	lea func3(pc),a0
	move.l #0x73797376,d0		| 'sysv': the System answers it
	.word _NewGestalt
	move.w d0,G_RECORD + R_E_DUP_SYSV(a5)
	lea func3(pc),a0
	move.l #0x73797376,d0
	.word _ReplaceGestalt
	move.w d0,G_RECORD + R_E_SYSV(a5)
	move.l #0x73797376,d0
	.word _Gestalt
	move.l a0,G_RECORD + R_SYSV_RESP(a5)

	move.l #0x76657273,d0		| 'vers': the Gestalt Manager's own version
	.word _Gestalt
	move.w d0,G_RECORD + R_E_VERS(a5)
	move.l a0,G_RECORD + R_VERS_RESP(a5)

	lea func4(pc),a0
	move.l #0x74737463,d0		| 'tstc': its function fails
	.word _NewGestalt
	move.l #0x74737463,d0
	.word _Gestalt
	move.w d0,G_RECORD + R_E_FUNC(a5)
	move.l a0,G_RECORD + R_FUNC_RESP(a5)

	bsr write_result
	.word _ExitToShell

| The selector functions, as Inside Macintosh declares them: FUNCTION f (selector: OSType; VAR response: LongInt): OSErr. On entry 0(sp) is
| the return address, 4(sp) the address of the response, 8(sp) the selector and 12(sp) the room for the result; the function pops the
| parameters and may change D0-D2, A0 and A1.
	.macro SELECTOR_END err
	move.w #\err,12(sp)
	movea.l (sp)+,a0
	addq.l #8,sp
	moveq #-1,d0
	moveq #-1,d1
	moveq #-1,d2
	movea.l d0,a1
	jmp (a0)
	.endm
func1:
	move.l 8(sp),G_SEEN(a5)
	movea.l 4(sp),a0
	move.l #0x00ABCDEF,(a0)
	SELECTOR_END 0
func2:
	movea.l 4(sp),a0
	move.l #0x22222222,(a0)
	SELECTOR_END 0
func3:
	movea.l 4(sp),a0
	move.l #0x00000999,(a0)
	SELECTOR_END 0
func4:
	movea.l 4(sp),a0
	move.l #0x44444444,(a0)
	SELECTOR_END DUP_FN_ERR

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
result_name:	.byte 18
	.ascii "GESTALT68K1.result"
