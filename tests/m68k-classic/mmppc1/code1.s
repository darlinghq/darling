| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the 68k-to-PowerPC Mixed Mode fixture. A classic 68k application loads a PowerPC fragment from its own data fork with GetDiskFragment
| (Inside Macintosh: PowerPC System Software, Code Fragment Manager), finds three routines with FindSymbol (each a transition vector), makes routine
| descriptors over them with NewRoutineDescriptor(..., kPowerPCISA) through _MixedModeDispatch, and calls them with a JSR to the descriptor (Mixed
| Mode Manager: the descriptor's first word is _MixedModeMagic, and the Mixed Mode Manager switches to the PowerPC routine): Combine with a Pascal
| frame (result space, then the parameters) and with a C frame (the parameters as longs, the result in D0), Bump with no parameter and no result,
| and GetCount with a 4-byte and a 2-byte Pascal result; it reads the counter the routines keep through MMCounter, a direct data area (TOC)
| export, whose address FindSymbol gives with the class kTOCCFragSymbol. It closes the connection and writes what it found to "MMPPC1.result". A step that fails
| skips the rest; R_STAGE says how far the program got.
	.include "mmppc1.inc"
	.ifdef OTHER_FILE
	.set FRAG_OFFSET, 0
	.else
	.set FRAG_OFFSET, DATA_OFFSET
	.endif
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 2 - 1,d0
1:	clr.w (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	| FSMakeFSSpec(0, 0, the application's name, &spec): the application's own file in the default directory; built with OTHER_FILE (the 24
	| mode), mmppc1.lib beside it, whose data fork is the container from its first byte
	move.w #1,G_RECORD + R_STAGE(a5)
	clr.w -(sp)
	clr.w -(sp)
	clr.l -(sp)
	pea frag_file(pc)
	pea G_SPEC(a5)
	moveq #1,d0
	.word _HighLevelFSDispatch
	move.w (sp)+,G_RECORD + R_SPEC_ERR(a5)
	bne done

	| GetDiskFragment(&spec, FRAG_OFFSET (DATA_OFFSET, or 0 for mmppc1.lib), 0 (to the end of the fork), "MMPPC", kLoadCFrag, &connID, &mainAddr, errName)
	move.w #2,G_RECORD + R_STAGE(a5)
	clr.w -(sp)
	pea G_SPEC(a5)
	move.l #FRAG_OFFSET,-(sp)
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
	move.l G_CID(a5),G_RECORD + R_CID(a5)

	| FindSymbol(connID, name, &address, &class) for the three routines
	move.w #3,G_RECORD + R_STAGE(a5)
	lea sym_combine(pc),a0
	bsr find
	move.l G_SYM(a5),G_TV_COMBINE(a5)
	move.l G_SYM(a5),G_RECORD + R_TV(a5)
	moveq #0,d0
	move.b G_CLASS(a5),d0
	move.w d0,G_RECORD + R_CLASS(a5)
	lea sym_bump(pc),a0
	bsr find
	move.l G_SYM(a5),G_TV_BUMP(a5)
	lea sym_count(pc),a0
	bsr find
	move.l G_SYM(a5),G_TV_COUNT(a5)
	lea sym_counter(pc),a0
	bsr find
	move.l G_SYM(a5),G_COUNTER(a5)
	moveq #0,d0
	move.b G_CLASS(a5),d0
	move.w d0,G_RECORD + R_TOC_CLASS(a5)
	tst.w G_RECORD + R_FIND_ERR(a5)
	bne done

	| the descriptors, kPowerPCISA; the first one twice
	move.w #4,G_RECORD + R_STAGE(a5)
	move.l G_TV_COMBINE(a5),a0
	move.l #PI_COMBINE_PASCAL,d1
	bsr new_desc
	move.l d0,G_UPP_CP(a5)
	move.l d0,G_RECORD + R_UPP_CP(a5)
	beq done
	move.l d0,a0
	moveq #0,d0
	move.b 17(a0),d0		| RoutineDescriptor: a 12-byte header, then the record, whose ISA byte is at offset 5
	move.w d0,G_RECORD + R_DESC_ISA(a5)
	move.l G_TV_COMBINE(a5),a0
	move.l #PI_COMBINE_PASCAL,d1
	bsr new_desc
	move.l d0,G_RECORD + R_UPP_AGAIN(a5)
	move.l G_TV_COMBINE(a5),a0
	move.l #PI_COMBINE_C,d1
	bsr new_desc
	move.l d0,G_UPP_CC(a5)
	move.l d0,G_RECORD + R_UPP_CC(a5)
	beq done
	move.l G_TV_BUMP(a5),a0
	move.l #PI_BUMP,d1
	bsr new_desc
	move.l d0,G_UPP_BUMP(a5)
	beq done
	move.l G_TV_COUNT(a5),a0
	move.l #PI_COUNT_PASCAL,d1
	bsr new_desc
	move.l d0,G_UPP_COUNT(a5)
	beq done
	move.l G_TV_COUNT(a5),a0
	move.l #PI_COUNT16_PASCAL,d1
	bsr new_desc
	move.l d0,G_UPP_COUNT16(a5)
	beq done

	| Combine through the Pascal descriptor: result space, a, b; the callee pops a and b
	move.w #5,G_RECORD + R_STAGE(a5)
	clr.l -(sp)
	move.l #COMBINE_A,-(sp)
	move.w #COMBINE_B,-(sp)
	move.l G_UPP_CP(a5),a0
	jsr (a0)
	move.l (sp)+,G_RECORD + R_PASCAL(a5)

	| Combine through the C descriptor: the parameters as longs, the last pushed first; the caller pops them, the result is in D0
	move.w #6,G_RECORD + R_STAGE(a5)
	move.l #COMBINE_C_B,-(sp)
	move.l #COMBINE_C_A,-(sp)
	move.l G_UPP_CC(a5),a0
	jsr (a0)
	addq.l #8,sp
	move.l d0,G_RECORD + R_C(a5)

	| Bump, BUMPS times, then GetCount with a long and with a short result
	move.w #7,G_RECORD + R_STAGE(a5)
	moveq #BUMPS - 1,d3
2:	move.l G_UPP_BUMP(a5),a0
	jsr (a0)
	dbra d3,2b
	clr.l -(sp)
	move.l G_UPP_COUNT(a5),a0
	jsr (a0)
	move.l (sp)+,G_RECORD + R_COUNT(a5)
	clr.w -(sp)
	move.l G_UPP_COUNT16(a5),a0
	jsr (a0)
	move.w (sp)+,G_RECORD + R_COUNT16(a5)
	move.l G_COUNTER(a5),a0
	move.l (a0),G_RECORD + R_COUNTER(a5)

	| DisposeRoutineDescriptor and CloseConnection(&connID)
	move.w #8,G_RECORD + R_STAGE(a5)
	move.l G_UPP_CP(a5),-(sp)
	moveq #1,d0
	.word _MixedModeDispatch
	clr.w -(sp)
	pea G_CID(a5)
	move.w #4,-(sp)
	.word _CodeFragmentDispatch
	move.w (sp)+,G_RECORD + R_CLOSE_ERR(a5)
	move.w #9,G_RECORD + R_STAGE(a5)

done:	bsr write_result
	.word _ExitToShell

| FindSymbol(connID, the name at a0, &G_SYM, &G_CLASS): the result or-ed into R_FIND_ERR
find:
	clr.l G_SYM(a5)
	clr.w -(sp)
	move.l G_CID(a5),-(sp)
	move.l a0,-(sp)
	pea G_SYM(a5)
	pea G_CLASS(a5)
	move.w #5,-(sp)
	.word _CodeFragmentDispatch
	move.w (sp)+,d0
	or.w d0,G_RECORD + R_FIND_ERR(a5)
	rts

| d0 = NewRoutineDescriptor(a0, d1, kPowerPCISA): the trap's Pascal frame, the ISA a byte in the high-order byte of its word
new_desc:
	clr.l -(sp)
	move.l a0,-(sp)
	move.l d1,-(sp)
	move.b #K_POWERPC_ISA,-(sp)
	moveq #0,d0
	.word _MixedModeDispatch
	move.l (sp)+,d0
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
	.ascii "MMPPC1.result"
	.even
	.ifdef OTHER_FILE
frag_file:	.byte 10
	.ascii "mmppc1.lib"
	.even
	.else
frag_file:
	.endif
app_name:	.byte 6
	.ascii "mmppc1"
	.even
frag_name:	.byte 5
	.ascii "MMPPC"
	.even
sym_combine:	.byte 9
	.ascii "MMCombine"
	.even
sym_bump:	.byte 6
	.ascii "MMBump"
	.even
sym_count:	.byte 10
	.ascii "MMGetCount"
	.even
sym_counter:	.byte 9
	.ascii "MMCounter"
	.even
