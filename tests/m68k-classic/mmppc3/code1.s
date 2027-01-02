| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the PowerPC routines and clock fixture. A classic 68k application loads a PowerPC fragment from its own data fork (as mmppc3 does) whose
| code makes a PowerPC routine descriptor of one of its routines, which 68k code calls with a JSR and PowerPC code through CallUniversalProc, hands
| routine pointers to the Time Manager (InsTime, PrimeTime: the bare transition vector and a PowerPC descriptor) and stores to Ticks, which 68k
| code reads. Writes what it found to "MMPPC3.result". A step that fails skips the rest; R_STAGE says how far the program got.
	.include "mmppc3.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 2 - 1,d0
1:	clr.w (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	| FSMakeFSSpec(0, 0, the application's name, &spec), then GetDiskFragment(&spec, DATA_OFFSET, 0, "MMPPC", kLoadCFrag, &connID, &mainAddr, errName)
	move.w #1,G_RECORD + R_STAGE(a5)
	clr.w -(sp)
	clr.w -(sp)
	clr.l -(sp)
	pea app_name(pc)
	pea G_SPEC(a5)
	moveq #1,d0
	.word _HighLevelFSDispatch
	move.w (sp)+,d0
	bne done
	move.w #2,G_RECORD + R_STAGE(a5)
	clr.w -(sp)
	pea G_SPEC(a5)
	move.l #DATA_OFFSET,-(sp)
	clr.l -(sp)
	pea frag_name(pc)
	move.l #K_LOAD_CFRAG,-(sp)
	pea G_CID(a5)
	pea G_MAIN(a5)
	pea G_ERRNAME(a5)
	move.w #2,-(sp)
	.word _CodeFragmentDispatch
	move.w (sp)+,G_RECORD + R_LOAD_ERR(a5)
	bne done

	| FindSymbol for the routines, and a kPowerPCISA descriptor over each transition vector
	move.w #3,G_RECORD + R_STAGE(a5)
	lea sym_makedesc(pc),a0
	move.l #PI_C_LONG,d1
	bsr find_desc
	move.l d0,G_UPP_MAKEDESC(a5)
	lea sym_calldesc(pc),a0
	move.l #PI_C_LONG_LONG2,d1
	bsr find_desc
	move.l d0,G_UPP_CALLDESC(a5)
	lea sym_arm(pc),a0
	move.l #PI_C_VOID,d1
	bsr find_desc
	move.l d0,G_UPP_ARM(a5)
	lea sym_fired(pc),a0
	move.l #PI_C_LONG,d1
	bsr find_desc
	move.l d0,G_UPP_FIRED(a5)
	lea sym_setticks(pc),a0
	move.l #PI_C_VOID_LONG,d1
	bsr find_desc
	move.l d0,G_UPP_SETTICKS(a5)
	tst.w G_RECORD + R_FIND_ERR(a5)
	bne done

	| the descriptor PowerPC code makes of Triple: a JSR with a C frame
	move.w #4,G_RECORD + R_STAGE(a5)
	move.l G_UPP_MAKEDESC(a5),a0
	jsr (a0)
	move.l d0,G_DESC(a5)
	move.l d0,G_RECORD + R_DESC(a5)
	beq done
	move.l d0,a0
	move.w (a0),G_RECORD + R_DESC_WORD(a5)
	cmp.w #MIXED_MODE_MAGIC,(a0)
	bne done
	move.w #5,G_RECORD + R_STAGE(a5)
	move.l #TRIPLE_X,-(sp)
	jsr (a0)
	addq.l #4,sp
	move.l d0,G_RECORD + R_JSR(a5)

	| CallDesc(it, TRIPLE_X): PowerPC code's CallUniversalProc of the descriptor
	move.w #6,G_RECORD + R_STAGE(a5)
	move.l #TRIPLE_X,-(sp)
	move.l G_DESC(a5),-(sp)
	move.l G_UPP_CALLDESC(a5),a0
	jsr (a0)
	addq.l #8,sp
	move.l d0,G_RECORD + R_CALLDESC(a5)

	| Arm(), then wait for both tasks
	move.w #7,G_RECORD + R_STAGE(a5)
	move.l G_UPP_ARM(a5),a0
	jsr (a0)
	move.l TICKS,d0
	add.l #FIRE_WAIT,d0
	move.l d0,G_DEADLINE(a5)
2:	move.l G_UPP_FIRED(a5),a0
	jsr (a0)
	move.l d0,G_RECORD + R_FIRED(a5)
	cmp.l #3,d0
	beq 3f
	move.l TICKS,d0
	cmp.l G_DEADLINE(a5),d0
	blt 2b
3:	move.w #8,G_RECORD + R_STAGE(a5)

	| SetTicks(TICKS_SET): 68k code reads the clock PowerPC code set
	move.l #TICKS_SET,-(sp)
	move.l G_UPP_SETTICKS(a5),a0
	jsr (a0)
	addq.l #4,sp
	move.l TICKS,G_RECORD + R_TICKS(a5)

	| CloseConnection(&connID)
	move.w #9,G_RECORD + R_STAGE(a5)
	clr.w -(sp)
	pea G_CID(a5)
	move.w #4,-(sp)
	.word _CodeFragmentDispatch
	move.w (sp)+,G_RECORD + R_CLOSE_ERR(a5)
	move.w #10,G_RECORD + R_STAGE(a5)

done:
	bsr write_result
	.word _ExitToShell

| d0 = NewRoutineDescriptor(FindSymbol(connID, the name at a0), d1, kPowerPCISA), 0 when FindSymbol fails (its result or-ed into R_FIND_ERR)
find_desc:
	move.l d1,-(sp)
	clr.l G_SYM(a5)
	clr.w -(sp)
	move.l G_CID(a5),-(sp)
	move.l a0,-(sp)
	pea G_SYM(a5)
	pea G_CLASS(a5)
	move.w #5,-(sp)
	.word _CodeFragmentDispatch
	move.w (sp)+,d0
	move.l (sp)+,d1
	or.w d0,G_RECORD + R_FIND_ERR(a5)
	bne 1f
	clr.l -(sp)
	move.l G_SYM(a5),-(sp)
	move.l d1,-(sp)
	move.b #K_POWERPC_ISA,-(sp)
	moveq #0,d0
	.word _MixedModeDispatch
	move.l (sp)+,d0
	rts
1:	moveq #0,d0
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
result_name:	.byte 13
	.ascii "MMPPC3.result"
	.even
app_name:	.byte 6
	.ascii "mmppc3"
	.even
frag_name:	.byte 5
	.ascii "MMPPC"
	.even
sym_makedesc:	.byte 10
	.ascii "MMMakeDesc"
	.even
sym_calldesc:	.byte 10
	.ascii "MMCallDesc"
	.even
sym_arm:	.byte 5
	.ascii "MMArm"
	.even
sym_fired:	.byte 7
	.ascii "MMFired"
	.even
sym_setticks:	.byte 10
	.ascii "MMSetTicks"
	.even
