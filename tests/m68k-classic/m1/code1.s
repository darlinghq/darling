| SPDX-License-Identifier: GPL-3.0-only
| 'CODE' 1 of the M1 fixture: main. Exercises what plan row M1 lists, writes the 32-byte result record to the file
| "M1.result" in the default directory, then calls _ExitToShell. Calling conventions: Memory Manager and File Manager
| traps take registers (IM: Memory, IM: Files); Resource Manager and Toolbox traps are Pascal, with the result space
| pushed first and the arguments popped by the routine. Registers D3-D4 survive every trap (only A0, A1, D0-D2 may
| change); A5 is the application's A5 world.
	.include "m1.inc"
	.text
seg1_start:
	.word JT_FIRST_SEG1, 1		| segment header: offset of this segment's first entry in the table, entry count
main:
	.if main - seg1_start != HEADER_SIZE + ENTRY_OFFSET
	.err
	.endif

	| The A5 world starts zeroed on a Mac, but this record is the test's output: clear it explicitly.
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	clr.w G_COUNTER(a5)
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	| _NewHandle (D0 = size, A0 = the handle), then MemErr read from low memory, not from D0.
	move.l #64,d0
	.word _NewHandle
	move.w LM_MemErr:w,d1
	move.l a0,d2
	beq 2f				| NIL handle
	tst.w d1
	bne 2f
	movea.l (a0),a1			| the master pointer
	move.l a1,d2
	beq 2f
	move.w #HANDLE_MARKER,(a1)
	move.w (a1),G_RECORD + R_HANDLE(a5)
	or.w #1,G_RECORD + R_FLAGS(a5)
2:

	| A _NewHandle larger than the SIZE partition: NIL, and the error code in D0 and in MemErr (-108).
	move.l #HUGE_REQUEST,d0
	.word _NewHandle
	move.w d0,d3
	move.w LM_MemErr:w,d1
	move.w d1,G_RECORD + R_MEMERR(a5)
	move.l a0,d2
	bne 3f
	cmp.w d1,d3
	bne 3f
	or.w #2,G_RECORD + R_FLAGS(a5)
3:

	| Trap availability (IM: Operating System Utilities, Trap Manager): a trap this System lacks has the address of
	| _Unimplemented, and a trap it has does not. D3 = _Unimplemented's address, D4 = the result bits.
	move.w #TN_Unimplemented,d0
	.word _GetToolTrapAddress
	move.l a0,d3
	moveq #0,d4
	move.w #TN_UnnamedOS,d0
	.word _GetOSTrapAddress
	cmp.l a0,d3
	bne 4f
	or.w #1,d4
4:	move.w #TN_SysBeep,d0
	.word _GetToolTrapAddress
	cmp.l a0,d3
	beq 5f
	or.w #2,d4
5:	move.w d4,G_RECORD + R_ABSENT(a5)

	| 'STR ' 128 from the resource fork: FUNCTION GetResource(theType: ResType; theID: INTEGER): Handle.
	clr.l -(sp)
	move.l #0x53545220,-(sp)	| 'STR '
	move.w #128,-(sp)
	.word _GetResource
	move.l (sp)+,d2
	beq 8f
	movea.l d2,a0
	movea.l (a0),a0
	move.l a0,d2
	beq 8f
	moveq #0,d0
	move.b (a0),d0			| the length byte
	addq.w #1,d0
	cmp.w #16,d0
	bls 7f
	moveq #16,d0
7:	subq.w #1,d0
	lea G_RECORD + R_STR(a5),a1
9:	move.b (a0)+,(a1)+
	dbra d0,9b
	or.w #4,G_RECORD + R_FLAGS(a5)
8:

	| Head-patch _SysBeep: remember the original, install ours, call the trap once.
	move.w #TN_SysBeep,d0
	.word _GetToolTrapAddress
	move.l a0,G_ORIG_SYSBEEP(a5)
	lea sysbeep_patch(pc),a0
	move.w #TN_SysBeep,d0
	.word _SetToolTrapAddress
	move.w #1,-(sp)			| PROCEDURE SysBeep(duration: INTEGER)
	.word _SysBeep
	move.w G_COUNTER(a5),G_RECORD + R_COUNTER(a5)

	| Segment 2 (not loaded yet) through the jump table; it calls segment 3 the same way.
	jsr JT_SEG2_CHECK(a5)
	move.w d0,G_RECORD + R_CHAIN(a5)

	| The result file through register-based File Manager calls. A file left by an earlier run is reused.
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
	| The file is closed whether or not the write worked; a short or missing file fails the run's byte check.
	lea G_PB(a5),a0
	.word _Close
finish:
	| Put the original _SysBeep back before leaving: the patch lives in this application's segment 1.
	move.l G_ORIG_SYSBEEP(a5),a0
	move.w #TN_SysBeep,d0
	.word _SetToolTrapAddress
	.word _ExitToShell

| The head patch: count the call, then jump to the original with the stack as the caller left it. A patch can run
| with another application's A5, so it finds ours through CurrentA5 (IM: Memory, low-memory globals).
sysbeep_patch:
	movea.l LM_CurrentA5:w,a0
	addq.w #1,G_COUNTER(a0)
	movea.l G_ORIG_SYSBEEP(a0),a0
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

result_name:
	.byte 9
	.ascii "M1.result"
