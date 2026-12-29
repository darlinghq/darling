| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the PowerPC-to-68k Mixed Mode fixture. A classic 68k application loads a PowerPC fragment from its own data fork with GetDiskFragment
| and calls its routines through descriptors it makes with NewRoutineDescriptor(kPowerPCISA), as mmppc1 does; here the PowerPC code reaches back
| into the 68k program (Inside Macintosh: PowerPC System Software, ch. 1 and 2): it reads and writes system globals in low memory, calls a 68k
| routine with CallUniversalProc, once through its bare address (a universal procedure pointer that is no descriptor is a 68K procedure pointer) and
| once through a descriptor 68k code made, and makes a descriptor of that 68k routine with NewRoutineDescriptor(kM68kISA), which 68k code then
| calls with a JSR. The 68k routine counts its calls in an A5 global, which shows it ran in the program's A5 world. The program writes what it
| found to "MMPPC2.result". A step that fails skips the rest; R_STAGE says how far the program got.
	.include "mmppc2.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 2 - 1,d0
1:	clr.w (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	move.l a5,G_RECORD + R_A5(a5)
	clr.w G_CBCOUNT(a5)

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

	| FindSymbol for the three routines, and a kPowerPCISA descriptor over each transition vector
	move.w #3,G_RECORD + R_STAGE(a5)
	lea sym_lowmem(pc),a0
	move.l #PI_C_LONG_LONG,d1
	bsr find_desc
	move.l d0,G_UPP_LOWMEM(a5)
	lea sym_callback(pc),a0
	move.l #PI_C_LONG_LONG2,d1
	bsr find_desc
	move.l d0,G_UPP_CALLBACK(a5)
	lea sym_makedesc(pc),a0
	move.l #PI_C_LONG_LONG,d1
	bsr find_desc
	move.l d0,G_UPP_MAKEDESC(a5)
	tst.w G_RECORD + R_FIND_ERR(a5)
	bne done

	| LowMem(SCRATCH_VALUE): the PowerPC code stores to ApplScratch and loads CurrentA5
	move.w #4,G_RECORD + R_STAGE(a5)
	clr.l APPL_SCRATCH
	move.l #SCRATCH_VALUE,-(sp)
	move.l G_UPP_LOWMEM(a5),a0
	jsr (a0)
	addq.l #4,sp
	move.l d0,G_RECORD + R_A5_SEEN(a5)
	move.l APPL_SCRATCH,G_RECORD + R_SCRATCH(a5)

	| CallBack(the callback's bare address, CB_X1)
	move.w #5,G_RECORD + R_STAGE(a5)
	move.l #CB_X1,-(sp)
	pea callback(pc)
	move.l G_UPP_CALLBACK(a5),a0
	jsr (a0)
	addq.l #8,sp
	move.l d0,G_RECORD + R_CB_BARE(a5)

	| CallBack(NewRoutineDescriptor(callback, PI_C_LONG_LONG, kM68kISA) made by 68k code, CB_X2)
	move.w #6,G_RECORD + R_STAGE(a5)
	clr.l -(sp)
	pea callback(pc)
	move.l #PI_C_LONG_LONG,-(sp)
	move.b #K_M68K_ISA,-(sp)
	moveq #0,d0
	.word _MixedModeDispatch
	move.l (sp)+,d0
	move.l d0,G_UPP_68K(a5)
	move.l d0,G_RECORD + R_UPP_68K(a5)
	beq done
	move.l #CB_X2,-(sp)
	move.l d0,-(sp)
	move.l G_UPP_CALLBACK(a5),a0
	jsr (a0)
	addq.l #8,sp
	move.l d0,G_RECORD + R_CB_DESC(a5)

	| MakeDesc(callback): PowerPC code's descriptor of the 68k routine, called by a JSR with a C frame
	move.w #7,G_RECORD + R_STAGE(a5)
	pea callback(pc)
	move.l G_UPP_MAKEDESC(a5),a0
	jsr (a0)
	addq.l #4,sp
	move.l d0,G_RECORD + R_UPP_PPC(a5)
	beq done
	move.l d0,a0
	move.w (a0),G_RECORD + R_UPP_PPC_WORD(a5)
	cmp.w #MIXED_MODE_MAGIC,(a0)
	bne done
	move.l #CB_X3,-(sp)
	jsr (a0)
	addq.l #4,sp
	move.l d0,G_RECORD + R_JSR(a5)

	| CloseConnection(&connID)
	move.w #8,G_RECORD + R_STAGE(a5)
	clr.w -(sp)
	pea G_CID(a5)
	move.w #4,-(sp)
	.word _CodeFragmentDispatch
	move.w (sp)+,G_RECORD + R_CLOSE_ERR(a5)
	move.w #9,G_RECORD + R_STAGE(a5)

done:	move.w G_CBCOUNT(a5),d0
	ext.l d0
	move.l d0,G_RECORD + R_CBCOUNT(a5)
	bsr write_result
	.word _ExitToShell

| The 68k routine the PowerPC code calls back: long callback(long x), C, returns x * 2 + 1 and counts its calls in the A5 global G_CBCOUNT
callback:
	move.l 4(sp),d0
	add.l d0,d0
	addq.l #1,d0
	addq.w #1,G_CBCOUNT(a5)
	rts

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
	.ascii "MMPPC2.result"
	.even
app_name:	.byte 6
	.ascii "mmppc2"
	.even
frag_name:	.byte 5
	.ascii "MMPPC"
	.even
sym_lowmem:	.byte 8
	.ascii "MMLowMem"
	.even
sym_callback:	.byte 10
	.ascii "MMCallBack"
	.even
sym_makedesc:	.byte 10
	.ascii "MMMakeDesc"
	.even
