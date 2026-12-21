| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1: resource-file switching and resource writes.
	.include "openrf1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w -(sp)
	.word _CurResFile
	move.w (sp)+,G_RECORD + R_APP_REF(a5)
	clr.l -(sp)
	move.l #0x54535431,-(sp)
	move.w #128,-(sp)
	.word _Get1Resource
	move.l (sp)+,G_RECORD + R_FIRST_HANDLE(a5)
	bsr get_err
	move.w d0,G_RECORD + R_FIRST_ERR(a5)
	pea new_name(pc)
	.word _CreateResFile
	bsr get_err
	move.w d0,G_RECORD + R_CREATE_ERR(a5)
	clr.w -(sp)
	pea new_name(pc)
	.word _OpenResFile
	move.w (sp)+,G_RECORD + R_NEW_REF(a5)
	bsr get_err
	move.w d0,G_RECORD + R_OPEN_ERR(a5)
	move.w G_RECORD + R_APP_REF(a5),-(sp)
	.word _UseResFile
	clr.l -(sp)
	move.l #0x54535431,-(sp)
	move.w #128,-(sp)
	.word _Get1Resource
	move.l (sp)+,G_RECORD + R_SECOND_HANDLE(a5)
	bsr get_err
	move.w d0,G_RECORD + R_SECOND_ERR(a5)
	move.w G_RECORD + R_NEW_REF(a5),-(sp)
	.word _UseResFile
	move.l #4,d0
	.word _NewHandle
	move.l a0,G_RECORD + R_NEW_HANDLE(a5)
	move.l G_RECORD + R_NEW_HANDLE(a5),a0
	move.l (a0),a0
	move.l #0x12345678,(a0)
	move.l G_RECORD + R_NEW_HANDLE(a5),-(sp)
	move.l #0x44415441,-(sp)
	move.w #7,-(sp)
	pea res_name(pc)
	.word _AddResource
	move.w LM_ResErr,G_RECORD + R_ADD_ERR(a5)
	move.l G_RECORD + R_NEW_HANDLE(a5),-(sp)
	.word _WriteResource
	bsr get_err
	move.w d0,G_RECORD + R_WRITE_ERR(a5)
	move.l G_RECORD + R_NEW_HANDLE(a5),-(sp)
	.word _ReleaseResource
	move.w G_RECORD + R_NEW_REF(a5),-(sp)
	.word _UpdateResFile
	move.w G_RECORD + R_NEW_REF(a5),-(sp)
	.word _CloseResFile
	clr.w -(sp)
	pea new_name(pc)
	.word _OpenResFile
	move.w (sp)+,G_RECORD + R_REOPEN_REF(a5)
	bsr get_err
	move.w d0,G_RECORD + R_REOPEN_ERR(a5)
	clr.l -(sp)
	move.l #0x44415441,-(sp)
	move.w #7,-(sp)
	.word _Get1Resource
	move.l (sp)+,G_RECORD + R_REOPEN_HANDLE(a5)
	bsr get_err
	move.w d0,G_RECORD + R_REOPEN_GET_ERR(a5)
	move.l G_RECORD + R_REOPEN_HANDLE(a5),a0
	move.l a0,d0
	beq 4f
	.word _GetHandleSize
	move.l d0,G_RECORD + R_REOPEN_SIZE(a5)
	move.l G_RECORD + R_REOPEN_HANDLE(a5),a0
	move.l (a0),a0
	move.l a0,d0
	beq 4f
	move.l (a0),G_RECORD + R_REOPEN_VALUE(a5)
4:
	move.w G_RECORD + R_REOPEN_REF(a5),-(sp)
	.word _CloseResFile
	bsr clear_pb
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 2f
	cmp.w #DUP_FN_ERR,d0
	bne finish
2:	bsr clear_pb
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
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
get_err:
	clr.w -(sp)
	.word _ResError
	move.w (sp)+,d0
	rts
clear_pb:
	lea G_PB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
3:	clr.l (a0)+
	dbra d0,3b
	rts
	.even
new_name:	.byte 8
	.ascii "rwrite1f"
res_name:	.byte 4
	.ascii "data"
result_name:	.byte 16
	.ascii "RESWRITE1.result"
