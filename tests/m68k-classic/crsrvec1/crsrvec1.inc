| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the crsrvec1 fixture (our own source, GNU as syntax for m68k-elf). The trap words are those of the universal interfaces and Inside
| Macintosh (volume I, QuickDraw: HideCursor, ShowCursor, ObscureCursor, ShieldCursor; Operating System Utilities, Trap Manager: GetOSTrapAddress,
| GetToolTrapAddress; Memory, Address Mode: SwapMMUMode); the vector addresses are Multiversal's QuickDraw.yaml (names and addresses only).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _HideCursor, 0xA852
	.set _ShowCursor, 0xA853
	.set _ObscureCursor, 0xA856
	.set _SwapMMUMode, 0xA05D
	.set _GetOSTrapAddress, 0xA346
	.set _GetToolTrapAddress, 0xA746
	.set JHideCursor, 0x0800
	.set JShowCursor, 0x0804
	.set JShieldCursor, 0x0808
	.set JCrsrObscure, 0x081C
	.set JVector574, 0x0574		| the OS trap table (0x400) slot of _SwapMMUMode (0x5D)
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -304			| an HFS parameter block, 128 bytes
	.set G_SP, -312			| the stack pointer before a call through a vector
	.set BELOW_A5, 448
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written to the file CRSRVEC1.result
	.set R_MAGIC, 0			| CRV1
	.set R_VEC_HIDE, 4		| the longs in JHideCursor, JShowCursor, JShieldCursor, JCrsrObscure and in the OS trap table slot 0x574
	.set R_VEC_SHOW, 8
	.set R_VEC_SHIELD, 12
	.set R_VEC_OBSCURE, 16
	.set R_VEC_574, 20
	.set R_TRAP_HIDE, 24		| GetToolTrapAddress of _HideCursor, _ShowCursor, _ObscureCursor; GetOSTrapAddress of _SwapMMUMode
	.set R_TRAP_SHOW, 28
	.set R_TRAP_OBSCURE, 32
	.set R_TRAP_SWAP, 36
	.set R_MODE_VEC, 40		| D0.B after the call through 0x574 with D0 = 1 (word)
	.set R_MODE_TRAP, 42		| D0.B after _SwapMMUMode with D0 = 1 (word)
	.set R_CALLS, 44		| the number of calls through a vector that returned (word)
	.set R_BAD, 46			| a bit per call through a vector after which sp or a kept register differed (word)
	.set RECORD_SIZE, 48
	.set RECORD_MAGIC, 0x43525631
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
	.set KEEP_D, 0x5A5AA5A5		| D3-D7 and A2-A4 hold these across each call
	.set KEEP_A, 0x00C0FFEE
