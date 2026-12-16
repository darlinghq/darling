| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the carbon1 fixture: a pure 68k application that calls a sample of the Toolbox traps that Darling's Carbon implements (the
| Apple Event Manager, the Alias Manager, FindFolder, the Dialog Manager's preloading calls, the colour conversions, the Resource Manager's
| FSp calls, the List Manager, PinRect and ReadDateTime) and writes what they returned to the file "CRB1.result" in its folder.
	.include "carbon1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 2 - 1,d0
1:	clr.w (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	bsr apple_events
	bsr aliases
	bsr folders
	bsr preloads
	bsr colours
	bsr resource_files
	bsr lists
	bsr utilities

	bsr write_result
	.word _ExitToShell

| ---- the Apple Event Manager: a record, a list, a descriptor
apple_events:
	move.l #0x12345678,G_VAL(a5)
	clr.w -(sp)
	clr.l -(sp)			| no prefix
	clr.l -(sp)			| its size
	move.w #0x0100,-(sp)		| a record
	pea G_DESC(a5)
	move.w #AE_CREATE_LIST,d0
	.word _AEDispatch
	move.w (sp)+,d0
	RESW S_AE_LIST
	| AEPutParamPtr(record, 'key1', 'long', &val, 4)
	clr.w -(sp)
	pea G_DESC(a5)
	move.l #0x6B657931,-(sp)
	move.l #0x6C6F6E67,-(sp)
	pea G_VAL(a5)
	move.l #4,-(sp)
	move.w #AE_PUT_PARAM_PTR,d0
	.word _AEDispatch
	move.w (sp)+,d0
	RESW S_AE_PUT
	bsr get_key1
	RESW S_AE_GET
	move.l G_BUF(a5),d0
	RESL S_AE_VAL_HI
	move.l G_SIZE(a5),d0
	RESW S_AE_SIZE
	move.l G_TYPE(a5),d0
	RESL S_AE_TYPE_HI
	| AECountItems(record, &count)
	clr.w -(sp)
	pea G_DESC(a5)
	pea G_CNT(a5)
	move.w #AE_COUNT_ITEMS,d0
	.word _AEDispatch
	move.w (sp)+,d0
	RESW S_AE_COUNT_ERR
	move.l G_CNT(a5),d0
	RESW S_AE_COUNT
	| AEDeleteParam(record, 'key1'), then the parameter is gone
	clr.w -(sp)
	pea G_DESC(a5)
	move.l #0x6B657931,-(sp)
	move.w #AE_DELETE_PARAM,d0
	.word _AEDispatch
	move.w (sp)+,d0
	RESW S_AE_DEL
	bsr get_key1
	RESW S_AE_GET_AGAIN
	clr.w -(sp)
	pea G_DESC(a5)
	move.w #AE_DISPOSE_DESC,d0
	.word _AEDispatch
	move.w (sp)+,d0
	RESW S_AE_DISPOSE
	| a list: AECreateList, AEPutPtr(list, 0, 'long', &val, 4), AEGetNthPtr(list, 1, 'long', &kw, &type, &buf, 4, &size)
	clr.w -(sp)
	clr.l -(sp)
	clr.l -(sp)
	clr.w -(sp)			| a list
	pea G_DESC(a5)
	move.w #AE_CREATE_LIST,d0
	.word _AEDispatch
	move.w (sp)+,d0
	RESW S_AE_LIST2
	clr.w -(sp)
	pea G_DESC(a5)
	clr.l -(sp)			| at the end
	move.l #0x6C6F6E67,-(sp)
	pea G_VAL(a5)
	move.l #4,-(sp)
	move.w #AE_PUT_PTR,d0
	.word _AEDispatch
	move.w (sp)+,d0
	RESW S_AE_PUTPTR
	clr.l G_BUF(a5)
	clr.w -(sp)
	pea G_DESC(a5)
	move.l #1,-(sp)
	move.l #0x6C6F6E67,-(sp)
	pea G_KW(a5)
	pea G_TYPE(a5)
	pea G_BUF(a5)
	move.l #4,-(sp)
	pea G_SIZE(a5)
	move.w #AE_GET_NTH_PTR,d0
	.word _AEDispatch
	move.w (sp)+,d0
	RESW S_AE_NTH
	move.l G_BUF(a5),d0
	RESW S_AE_NTH_VAL
	clr.w -(sp)
	pea G_DESC(a5)
	move.w #AE_DISPOSE_DESC,d0
	.word _AEDispatch
	addq.l #2,sp
	| a descriptor made from text
	clr.w -(sp)
	move.l #0x54455854,-(sp)	| 'TEXT'
	pea text_hello(pc)
	move.l #5,-(sp)
	pea G_DESC2(a5)
	move.w #AE_CREATE_DESC,d0
	.word _AEDispatch
	move.w (sp)+,d0
	RESW S_AE_DESC
	clr.w -(sp)
	pea G_DESC2(a5)
	move.w #AE_DISPOSE_DESC,d0
	.word _AEDispatch
	addq.l #2,sp
	rts

| AEGetParamPtr(record, 'key1', 'long', &type, &buf, 4, &size): the result stays in the word that follows the call's frame
get_key1:
	clr.l G_BUF(a5)
	clr.l G_SIZE(a5)
	clr.l G_TYPE(a5)
	clr.w -(sp)
	pea G_DESC(a5)
	move.l #0x6B657931,-(sp)
	move.l #0x6C6F6E67,-(sp)
	pea G_TYPE(a5)
	pea G_BUF(a5)
	move.l #4,-(sp)
	pea G_SIZE(a5)
	move.w #AE_GET_PARAM_PTR,d0
	.word _AEDispatch
	move.w (sp)+,d0
	rts

| ---- the Alias Manager: an alias to the application file and back
aliases:
	bsr make_spec_app
	RESW S_FSSPEC
	| NewAlias(NIL, &spec, &alias)
	clr.l G_ALIAS(a5)
	clr.w -(sp)
	clr.l -(sp)
	pea G_SPEC(a5)
	pea G_ALIAS(a5)
	moveq #2,d0
	.word _AliasDispatch
	move.w (sp)+,d0
	RESW S_ALIAS_NEW
	| ResolveAlias(NIL, alias, &spec2, &changed)
	st G_FLAG(a5)
	clr.w -(sp)
	clr.l -(sp)
	move.l G_ALIAS(a5),-(sp)
	pea G_SPEC2(a5)
	pea G_FLAG(a5)
	moveq #3,d0
	.word _AliasDispatch
	move.w (sp)+,d0
	RESW S_ALIAS_RESOLVE
	moveq #0,d0
	move.b G_SPEC2 + 6(a5),d0	| the first byte of the name: its length
	RESW S_ALIAS_NAMELEN
	moveq #0,d0
	move.b G_FLAG(a5),d0
	RESW S_ALIAS_CHANGED
	rts

| FSMakeFSSpec(0, 0, "carbon1", &spec) -> D0
make_spec_app:
	clr.w -(sp)
	clr.w -(sp)
	clr.l -(sp)
	pea app_name(pc)
	pea G_SPEC(a5)
	moveq #1,d0
	.word _HighLevelFS
	move.w (sp)+,d0
	rts

| ---- FindFolder(kOnSystemDisk, 'pref', kDontCreateFolder, &vref, &dirid)
folders:
	clr.l G_DIRID(a5)
	clr.w -(sp)
	move.w #-32768,-(sp)
	move.l #0x70726566,-(sp)
	clr.w -(sp)
	pea G_VREF(a5)
	pea G_DIRID(a5)
	moveq #0,d0
	.word _AliasDispatch
	move.w (sp)+,d0
	RESW S_FIND_ERR
	moveq #0,d0
	tst.l G_DIRID(a5)
	beq 1f
	moveq #1,d0
1:	RESW S_FIND_DIR
	| a volume that does not exist: an error, and the call returns
	clr.w -(sp)
	move.w #-12345,-(sp)
	move.l #0x70726566,-(sp)
	clr.w -(sp)
	pea G_VREF(a5)
	pea G_DIRID(a5)
	moveq #0,d0
	.word _AliasDispatch
	move.w (sp)+,d0
	RESW S_FIND_ERR2
	rts

| ---- CouldAlert, FreeAlert, CouldDialog, FreeDialog: they return and leave the stack as it was
preloads:
	move.l sp,a0
	move.w #128,-(sp)
	.word _CouldAlert
	move.w #128,-(sp)
	.word _FreeAlert
	move.w #129,-(sp)
	.word _CouldDialog
	move.w #129,-(sp)
	.word _FreeDialog
	moveq #1,d0
	cmp.l sp,a0
	beq 1f
	moveq #0,d0
1:	RESW S_COULD
	rts

| ---- the colour conversions of pure red
colours:
	move.w #0xFFFF,G_RGB(a5)
	clr.w G_RGB + 2(a5)
	clr.w G_RGB + 4(a5)
	pea G_RGB(a5)
	pea G_HSV(a5)
	move.w #8,-(sp)			| RGB2HSV
	.word _ColorDispatch
	move.w G_HSV(a5),d0
	RESW S_HSV_H
	move.w G_HSV + 2(a5),d0
	RESW S_HSV_S
	move.w G_HSV + 4(a5),d0
	RESW S_HSV_V
	pea G_HSV(a5)
	pea G_RGB2(a5)
	move.w #7,-(sp)			| HSV2RGB
	.word _ColorDispatch
	move.w G_RGB2(a5),d0
	RESW S_HSV_R
	move.w G_RGB2 + 2(a5),d0
	RESW S_HSV_G
	move.w G_RGB2 + 4(a5),d0
	RESW S_HSV_B
	pea G_RGB(a5)
	pea G_HSV(a5)
	move.w #6,-(sp)			| RGB2HSL
	.word _ColorDispatch
	move.w G_HSV(a5),d0
	RESW S_HSL_H
	move.w G_HSV + 2(a5),d0
	RESW S_HSL_S
	move.w G_HSV + 4(a5),d0
	RESW S_HSL_L
	pea G_HSV(a5)
	pea G_RGB2(a5)
	move.w #5,-(sp)			| HSL2RGB
	.word _ColorDispatch
	move.w G_RGB2(a5),d0
	RESW S_HSL_R
	move.w G_RGB2 + 2(a5),d0
	RESW S_HSL_G
	move.w G_RGB2 + 4(a5),d0
	RESW S_HSL_B
	rts

| ---- FSpCreateResFile and FSpOpenResFile, then HOpenResFile of the same file
resource_files:
	clr.w -(sp)
	clr.w -(sp)
	clr.l -(sp)
	pea res_name(pc)
	pea G_SPEC(a5)
	moveq #1,d0
	.word _HighLevelFS
	move.w (sp)+,d0
	RESW S_FSSPEC_NEW
	| FSpCreateResFile(&spec, 'CRB1', 'rsrc', 0)
	pea G_SPEC(a5)
	move.l #0x43524231,-(sp)
	move.l #0x72737263,-(sp)
	clr.w -(sp)
	moveq #14,d0
	.word _HighLevelFS
	| FSpOpenResFile(&spec, fsRdWrPerm)
	clr.w -(sp)
	pea G_SPEC(a5)
	move.w #0x0300,-(sp)
	moveq #13,d0
	.word _HighLevelFS
	move.w (sp)+,d0
	move.w d0,G_REFNUM(a5)
	RESW S_RES_OPEN
	clr.w -(sp)
	.word _ResError
	move.w (sp)+,d0
	RESW S_RES_ERR
	move.w G_REFNUM(a5),-(sp)
	.word _CloseResFile
	| HOpenResFile(vRefNum, dirID, name, fsRdPerm): the volume and directory of the spec
	clr.w -(sp)
	move.w G_SPEC(a5),-(sp)
	move.l G_SPEC + 2(a5),-(sp)
	pea G_SPEC + 6(a5)
	move.w #0x0100,-(sp)
	.word 0xA81A
	move.w (sp)+,d0
	move.w d0,G_REFNUM(a5)
	RESW S_RES_OPEN_AGAIN
	move.w G_REFNUM(a5),-(sp)
	.word _CloseResFile
	rts

| ---- a list of one column: LNew, LAddRow, LSetCell, LGetCell, LDispose
lists:
	move.w #50,G_RECT(a5)
	move.w #50,G_RECT + 2(a5)
	move.w #200,G_RECT + 4(a5)
	move.w #300,G_RECT + 6(a5)
	clr.l -(sp)
	clr.l -(sp)			| no storage
	pea G_RECT(a5)
	pea title_none(pc)
	clr.w -(sp)			| not visible
	clr.w -(sp)			| documentProc
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_WIN(a5)
	move.l G_WIN(a5),d0
	sne d0
	ext.w d0
	neg.w d0
	RESW S_WIN
	| LNew(&view, &bounds, cellsize, 0, window, drawIt, hasGrow, scrollH, scrollV)
	clr.w G_RECT(a5)
	clr.w G_RECT + 2(a5)
	move.w #100,G_RECT + 4(a5)
	move.w #100,G_RECT + 6(a5)
	clr.l G_RECT2(a5)		| rows 0..0
	clr.w G_RECT2(a5)
	clr.w G_RECT2 + 2(a5)
	clr.w G_RECT2 + 4(a5)
	move.w #1,G_RECT2 + 6(a5)	| one column
	clr.l -(sp)
	pea G_RECT(a5)
	pea G_RECT2(a5)
	move.l #(16 << 16) + 100,-(sp)
	clr.w -(sp)
	move.l G_WIN(a5),-(sp)
	clr.w -(sp)
	clr.w -(sp)
	clr.w -(sp)
	clr.w -(sp)
	move.w #0x44,-(sp)
	.word _ListDispatch
	move.l (sp)+,G_LIST(a5)
	moveq #0,d0
	tst.l G_LIST(a5)
	beq 1f
	moveq #1,d0
1:	RESW S_LIST
	tst.l G_LIST(a5)
	beq 9f
	| LAddRow(2, 0, list)
	clr.w -(sp)
	move.w #2,-(sp)
	clr.w -(sp)
	move.l G_LIST(a5),-(sp)
	move.w #8,-(sp)
	.word _ListDispatch
	move.w (sp)+,d0
	RESW S_LIST_ADDROW
	| LSetCell("xyz", 3, cell (row 1, column 0), list)
	pea list_text(pc)
	move.w #3,-(sp)
	move.l #0x00010000,-(sp)
	move.l G_LIST(a5),-(sp)
	move.w #0x58,-(sp)
	.word _ListDispatch
	| LGetCell(&buf, &len, cell (row 1, column 0), list)
	move.l #0x41414141,G_CELLBUF(a5)
	move.w #32,G_LEN(a5)
	pea G_CELLBUF(a5)
	pea G_LEN(a5)
	move.l #0x00010000,-(sp)
	move.l G_LIST(a5),-(sp)
	move.w #0x38,-(sp)
	.word _ListDispatch
	move.w G_LEN(a5),d0
	RESW S_LIST_LEN
	moveq #0,d0
	move.b G_CELLBUF(a5),d0
	RESW S_LIST_BYTE0
	moveq #0,d0
	move.b G_CELLBUF + 2(a5),d0
	RESW S_LIST_BYTE2
	| a cell that was never set has no data
	move.w #32,G_LEN(a5)
	pea G_CELLBUF(a5)
	pea G_LEN(a5)
	clr.l -(sp)
	move.l G_LIST(a5),-(sp)
	move.w #0x38,-(sp)
	.word _ListDispatch
	move.w G_LEN(a5),d0
	RESW S_LIST_EMPTY
	move.l G_LIST(a5),-(sp)
	move.w #0x28,-(sp)
	.word _ListDispatch
9:	move.l G_WIN(a5),-(sp)
	.word _DisposeWindow
	rts

| ---- PinRect and ReadDateTime
utilities:
	clr.w G_RECT(a5)
	clr.w G_RECT + 2(a5)
	move.w #100,G_RECT + 4(a5)
	move.w #100,G_RECT + 6(a5)
	clr.l -(sp)
	pea G_RECT(a5)
	move.l #(200 << 16) + 50,-(sp)	| a point below the rectangle
	.word _PinRect
	move.l (sp)+,d0
	move.l d0,-(sp)
	swap d0
	RESW S_PIN_V
	move.l (sp)+,d0
	RESW S_PIN_H
	clr.l G_SECS(a5)
	lea G_SECS(a5),a0
	.word _ReadDateTime
	RESW S_DATE_ERR
	move.l G_SECS(a5),d0
	swap d0
	RESW S_DATE_HI
	rts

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
result_name:	.byte 11
	.ascii "CRB1.result"
	.even
app_name:	.byte 7
	.ascii "carbon1"
	.even
res_name:	.byte 10
	.ascii "carbon1res"
	.even
title_none:	.byte 0
	.even
text_hello:	.ascii "hello"
	.even
list_text:	.ascii "xyz"
	.even
