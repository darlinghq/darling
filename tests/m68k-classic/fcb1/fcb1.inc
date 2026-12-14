| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the fcb1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set G_QD_THEPORT, -4
	.set G_RECORD, -200		| the result record, RECORD_SIZE bytes
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set G_PB2, -456		| a second one
	.set BELOW_A5, 480
| Low memory (Inside Macintosh: Files): FCBSPtr, VCBQHdr (qFlags, qHead, qTail) and DefVCBPtr
	.set LM_FCBSPTR, 0x34E
	.set LM_FSFCBLEN, 0x3F6
	.set LM_DEFVCB, 0x352
	.set LM_VCBQHDR, 0x356
| The result record, written big-endian to the file FCB1.result.
	.set R_MAGIC, 0			| 'FCB1'
	.set R_REF, 4			| word: the reference number HOpen gave
	.set R_FLNM, 6			| long: fcbFlNm
	.set R_EOF, 10			| long: fcbEOF
	.set R_VPTR, 14			| long: fcbVPtr
	.set R_QHEAD, 18		| long: the head of VCBQHdr
	.set R_DEFVCB, 22		| long: DefVCBPtr
	.set R_DIRID, 26		| long: fcbDirID
	.set R_NAME, 30			| long: the length and 3 characters of fcbCName
	.set R_LENGTH, 34		| word: the first word of the table
	.set R_VSIG, 36			| word: vcbSigWord of the volume the block points to
	.set R_AFTER, 38		| long: fcbFlNm after Close
	.set R_TABLE, 42		| long: FCBSPtr
	.set R_FCBLEN, 46		| word: FSFCBLen
	.set RECORD_SIZE, 48
	.set RECORD_MAGIC, 0x46434231
	.set PB_SIZE, 128
	.set IO_NAMEPTR, 18
	.set IO_REFNUM, 24
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_RD_PERM, 1
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
