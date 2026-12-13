| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the carbon1 fixture (our own source, GNU as syntax for m68k-elf). Trap words and selectors are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91). The Apple Event
| Manager selectors go in D0.w and carry the size of the arguments in words in their high byte.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B
	.set _NewWindow, 0xA913
	.set _DisposeWindow, 0xA914
	.set _AEDispatch, 0xA816		| Pack8
	.set _AliasDispatch, 0xA823
	.set _HighLevelFS, 0xAA52
	.set _ListDispatch, 0xA9E7		| Pack0
	.set _ColorDispatch, 0xA82E		| Pack12
	.set _CouldAlert, 0xA989
	.set _FreeAlert, 0xA98A
	.set _CouldDialog, 0xA979
	.set _FreeDialog, 0xA97A
	.set _PinRect, 0xA94E
	.set _ReadDateTime, 0xA039
	.set _CloseResFile, 0xA99A
	.set _ResError, 0xA9AF

| Apple Event Manager selectors
	.set AE_CREATE_LIST, 0x0706
	.set AE_PUT_PARAM_PTR, 0x0A0F
	.set AE_GET_PARAM_PTR, 0x0E11
	.set AE_COUNT_ITEMS, 0x0407
	.set AE_DELETE_PARAM, 0x0413
	.set AE_DISPOSE_DESC, 0x0204
	.set AE_PUT_PTR, 0x0A08
	.set AE_GET_NTH_PTR, 0x100A
	.set AE_CREATE_DESC, 0x0825
	.set AE_SIZE_OF_NTH_ITEM, 0x0829

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. Below A5: the QuickDraw globals InitGraf fills (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -256		| the result record, RECORD_SIZE bytes
	.set G_PB, -384			| an HFS parameter block, 128 bytes
	.set G_DESC, -392		| an AEDesc
	.set G_DESC2, -400
	.set G_VAL, -404		| long
	.set G_BUF, -408		| long
	.set G_TYPE, -412		| long
	.set G_SIZE, -416		| long
	.set G_CNT, -420		| long
	.set G_KW, -424			| long
	.set G_SPEC, -500		| an FSSpec, 70 bytes
	.set G_SPEC2, -576		| another
	.set G_ALIAS, -580		| long: an AliasHandle
	.set G_FLAG, -582		| word: a Boolean
	.set G_VREF, -584		| word
	.set G_DIRID, -588		| long
	.set G_RGB, -594		| an RGBColor, 6 bytes
	.set G_HSV, -600		| an HSVColor / HSLColor
	.set G_RGB2, -606
	.set G_WIN, -610		| long: a WindowPtr
	.set G_LIST, -614		| long: a ListHandle
	.set G_CELLBUF, -646		| 32 bytes
	.set G_LEN, -648		| word
	.set G_RECT, -656		| a Rect
	.set G_RECT2, -664		| a Rect
	.set G_REFNUM, -666		| word
	.set G_SECS, -670		| long
	.set BELOW_A5, 800
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file CRB1.result: a magic and RESULT_COUNT words.
	.set R_MAGIC, 0			| CRB1
	.set R_WORDS, 4
	.set RESULT_COUNT, 60
	.set RECORD_SIZE, 4 + 2 * RESULT_COUNT
	.set RECORD_MAGIC, 0x43524231
| The slots of the record (word numbers)
	.set S_AE_LIST, 0		| AECreateList (record)
	.set S_AE_PUT, 1		| AEPutParamPtr
	.set S_AE_GET, 2		| AEGetParamPtr
	.set S_AE_VAL_HI, 3		| the value read back
	.set S_AE_VAL_LO, 4
	.set S_AE_SIZE, 5		| the size AEGetParamPtr reported
	.set S_AE_TYPE_HI, 6		| the type it reported
	.set S_AE_TYPE_LO, 7
	.set S_AE_COUNT_ERR, 8		| AECountItems
	.set S_AE_COUNT, 9
	.set S_AE_DEL, 10		| AEDeleteParam
	.set S_AE_GET_AGAIN, 11		| AEGetParamPtr of the deleted parameter
	.set S_AE_DISPOSE, 12		| AEDisposeDesc
	.set S_AE_LIST2, 13		| AECreateList (list)
	.set S_AE_PUTPTR, 14		| AEPutPtr
	.set S_AE_NTH, 15		| AEGetNthPtr
	.set S_AE_NTH_VAL, 16		| the value, low word
	.set S_AE_DESC, 17		| AECreateDesc
	.set S_AE_NTH_SIZE, 18		| AESizeOfNthItem error
	.set S_FSSPEC, 20		| FSMakeFSSpec of the application file
	.set S_ALIAS_NEW, 21		| NewAlias
	.set S_ALIAS_RESOLVE, 22	| ResolveAlias
	.set S_ALIAS_NAMELEN, 23	| the length of the name in the resolved spec
	.set S_ALIAS_CHANGED, 24	| the wasChanged flag
	.set S_FIND_ERR, 25		| FindFolder
	.set S_FIND_DIR, 26		| non-zero when it gave a directory ID
	.set S_COULD, 27		| 1 when CouldAlert, FreeAlert, CouldDialog and FreeDialog returned
	.set S_HSV_H, 28		| RGB2HSV of red
	.set S_HSV_S, 29
	.set S_HSV_V, 30
	.set S_HSV_R, 31		| and back
	.set S_HSV_G, 32
	.set S_HSV_B, 33
	.set S_HSL_H, 34		| RGB2HSL of red
	.set S_HSL_S, 35
	.set S_HSL_L, 36
	.set S_HSL_R, 37		| and back
	.set S_HSL_G, 38
	.set S_HSL_B, 39
	.set S_FSSPEC_NEW, 40		| FSMakeFSSpec of a file that does not exist (fnfErr)
	.set S_RES_OPEN, 41		| FSpOpenResFile: the reference number
	.set S_RES_ERR, 42		| ResError after it
	.set S_RES_OPEN_AGAIN, 43	| HOpenResFile of the same file: a reference number
	.set S_WIN, 44			| non-zero when NewWindow gave a window
	.set S_LIST, 45			| non-zero when LNew gave a list
	.set S_LIST_ADDROW, 46		| LAddRow
	.set S_LIST_LEN, 47		| the length LGetCell gave for the cell it was set
	.set S_LIST_BYTE0, 48		| the first byte of its data
	.set S_LIST_BYTE2, 49		| the third
	.set S_PIN_V, 50		| PinRect
	.set S_PIN_H, 51
	.set S_DATE_ERR, 52		| ReadDateTime
	.set S_DATE_HI, 53		| the high word of the seconds
	.set S_LIST_EMPTY, 54		| LGetCell of a cell never set: its length
	.set S_FIND_ERR2, 55		| FindFolder with an invalid volume

	.set PB_SIZE, 128
	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48

	.macro RESW slot
	move.w d0,G_RECORD + R_WORDS + 2 * \slot(a5)
	.endm
	.macro RESL slot
	move.l d0,-(sp)
	swap d0
	move.w d0,G_RECORD + R_WORDS + 2 * \slot(a5)
	move.l (sp)+,d0
	move.w d0,G_RECORD + R_WORDS + 2 * \slot + 2(a5)
	.endm
