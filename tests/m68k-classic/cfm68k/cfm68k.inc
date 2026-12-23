| SPDX-License-Identifier: GPL-3.0-only
| Layout of the CFM-68K application fixture (our own source, GNU as syntax for m68k-elf). The 68k sources include it; the
| generator, the checker and the C round trip read its .set lines through common/incparse.py (no `|` inside an
| expression: it starts a comment in this syntax; offsets inside segments are in words so no division is needed).
|
| Sources (clean room: public documents and Darling's own tables only):
|   RT   = "Mac OS Runtime Architectures" (Apple, 1997), Figures 9-1 to 9-5 and 6-6 (segment header, jump table, application
|          transition vector, CODE 0, rseg 0), 2-11 to 2-15 (A5 and the glue that loads it), 5-4 to 5-9 (C calling
|          convention), 8-24 to 8-27 and Listing 8-6 (vectors and relocations); our reading of them is src/libpef/CFM68K.md.
|   MMM  = Inside Macintosh: PowerPC System Software, "Mixed Mode Manager" (Apple, public PDF) for the routine descriptor.
|   The trap words are the ones in tools/classic-gen's generated classic_traps.h (Multiversal defs, MIT): SegmentLdr
|   LoadSeg 0xA9F0, UnloadSeg 0xA9F1, ExitToShell 0xA9F4; ResourceMgr GetResource 0xA9A0; MemoryMgr HLock 0xA029;
|   ToolboxUtil BitXor 0xA859; OSUtil GetTrapAddress 0xA146 and SetTrapAddress 0xA047 with the flag bits 0x200 (newTraps)
|   and 0x400 (tool), so the variants used here are _GetToolTrapAddress 0xA746 and _SetToolTrapAddress 0xA647.
| Choices RT leaves open are labelled GUESS CF1 to CF17 in README.md.

| Trap words.
	.set _GetResource, 0xA9A0
	.set _HLock, 0xA029
	.set _LoadSeg, 0xA9F0
	.set _UnloadSeg, 0xA9F1
	.set _ExitToShell, 0xA9F4
	.set _BitXor, 0xA859
	.set _InitGraf, 0xA86E		| the traps the Appearance checks need (the generated classic_traps.h): InitGraf, InitWindows, NewWindow
	.set _InitWindows, 0xA912
	.set _NewWindow, 0xA913
	.set _SetPort, 0xA873
	.set _Gestalt, 0xA1AD		| D0 = selector, returns D0 = OSErr and A0 = the response (Multiversal Gestalt.yaml)
	.set _GetToolTrapAddress, 0xA746
	.set _SetToolTrapAddress, 0xA647
	.set TN_LoadSeg, 0x1F0		| trap numbers: the trap word with the flag bits cleared
	.set TN_UnloadSeg, 0x1F1
	.set CODE_TYPE, 0x434F4445	| 'CODE'

| Segment header (RT Figure 9-1): 0x28 bytes, then code. Offsets of routines in a segment count from the start of the
| segment, header included (CF3), and are in words in a transition vector (RT 9-7).
	.set SEG_HEADER, 0x28
	.set SEG_VERSION, 0xFFFD
	.set SEGNO_UNIT, 0x200000	| a vector's third long: segment number * this + word offset (CF4: segment bits 30-21, offset bits 20-0)
	.set VEC_OFFSET_MASK, 0x1FFFFF
	.set VEC_SEGNO_SHIFT, 21
	.set VEC_SEGNO_MASK, 0x3FF

| Routines in the segments. One entry per routine; a routine's offset in bytes is twice its word offset.
	.set SEG1_MAIN_W, 0x14		| main, the fragment's main entry (CG20)
	.set SEG1_MAIN, SEG1_MAIN_W * 2
	.set SEG1_BASE_W, 0x198		| seg1_base, called through the jump table
	.set SEG1_BASE, SEG1_BASE_W * 2
	.set SEG1_CB_W, 0x1A8		| callback, called through a routine descriptor
	.set SEG1_CB, SEG1_CB_W * 2
	.set SEG1_GN_W, 0x1B8		| gestalt_fn, the selector function Gestalt calls through a routine descriptor
	.set SEG1_GN, SEG1_GN_W * 2
	.set SEG2_VALUE_W, 0x14		| seg2_value, called through the jump table
	.set SEG2_VALUE, SEG2_VALUE_W * 2
	.set SEG2_TRIPLE_W, 0x30	| seg2_triple, called through a transition vector
	.set SEG2_TRIPLE, SEG2_TRIPLE_W * 2

| The code section of the container (the model %_segLoader and its helpers, our own code: CF1, CF2).
	.set SEGLOADER_OFF, 0		| the "%_segLoader offset" every vector holds before preparation
	.set LOADSEG_PATCH_OFF, 0x40
	.set UNLOADSEG_PATCH_OFF, 0x60
	.set LOAD_SEGMENT_OFF, 0x70
	.set INSTALL_OFF, 0xC0		| the fragment's init routine: installs the _LoadSeg and _UnloadSeg patches

| Globals below A5 (negative offsets from A5), all zero at launch. The A5 world's below-A5 size is derived from the
| lowest one: every global must lie inside it.
	.set G_SEGTAB, -32		| 8 longs: the address of each loaded segment, 0 while it is not loaded (model)
	.set G_ORIG_LOADSEG, -36
	.set G_ORIG_UNLOADSEG, -40
	.set G_R_XOR, -44
	.set G_R_SEG2, -48
	.set G_R_TRIPLE, -52
	.set G_R_TRIPLE2, -56
	.set G_R_CB, -60
	.set G_CB_A5, -64
	.set G_CB_COUNT, -68		| the callback's own counter: it runs once
	.set G_R_NG, -72		| NewGestalt's result
	.set G_R_GERR, -76		| Gestalt's result
	.set G_R_GRESP, -80		| Gestalt's response, written by the selector function
	.set G_GN_A5, -84		| the A5 the selector function ran with
	.set GLOBALS_LOWEST, 88		| 8-aligned, at least the largest -G_ above
	.set BELOW_A5, GLOBALS_LOWEST

| The A5 world. BELOW_A5 bytes of globals, then A5 = the build-time A5 offset in the data section (CG9), then 32 zero
| bytes, the jump table (RT Figure 9-2), the transition vector table (Figure 9-3), the imported pointers, the routine
| descriptors. All offsets with a JT_ or VEC_ or G_IMPORT or RD prefix are from A5.
	.set A5_OFF, BELOW_A5
	.set JT_OFF, 32
	.set JT_ENTRY, 8
	.set JT_CLASSIC, JT_OFF		| $0004, MOVE.W #6,-(SP), _LoadSeg
	.set JT_FLAG, JT_CLASSIC + JT_ENTRY	| 0, $FFFD, 0 (CG5)
	.set JT_RESERVED, JT_FLAG + JT_ENTRY
	.set JT_SEG1_BASE, JT_RESERVED + JT_ENTRY	| segment number, _LoadSeg, byte offset (CF5)
	.set JT_SEG2_VALUE, JT_SEG1_BASE + JT_ENTRY
	.set JT_END, JT_SEG2_VALUE + JT_ENTRY
	.set VEC_SIZE, 12
	.set VEC_MAIN, JT_END		| the vectors of segment 1 come first, then segment 2's, then the init vector
	.set VEC_CB, VEC_MAIN + VEC_SIZE
	.set VEC_GN, VEC_CB + VEC_SIZE
	.set VEC_TRIPLE, VEC_GN + VEC_SIZE
	.set VEC_INIT, VEC_TRIPLE + VEC_SIZE
	.set VEC_END, VEC_INIT + VEC_SIZE
	.set G_IMPORT_CUP, VEC_END	| pointer to the imported CallUniversalProc vector, 0 until the loader fills it
	.set G_IMPORT_NG, G_IMPORT_CUP + 4	| pointer to the imported NewGestalt vector
	.set RD_OFF, G_IMPORT_NG + 4	| the callback's static routine descriptor (MMM Listing 2-5)
	.set RD_SIZE, 32
	.set RD_GN_OFF, RD_OFF + RD_SIZE	| the selector function's
	.set G_IMPORT_REG, RD_GN_OFF + RD_SIZE	| pointer to the imported RegisterAppearanceClient vector (AppearanceLib)
	.set G_IMPORT_STWB, G_IMPORT_REG + 4	| pointer to the imported SetThemeWindowBackground vector
	.set G_IMPORT_MBH, G_IMPORT_STWB + 4	| pointer to the imported GetThemeMenuBarHeight vector
	.set G_IMPORT_ITIC, G_IMPORT_MBH + 4	| pointer to the imported IsThemeInColor vector
	.set G_IMPORT_FRECT, G_IMPORT_ITIC + 4	| pointer to the imported DrawThemeFocusRect vector
	.set G_IMPORT_NVER, G_IMPORT_FRECT + 4	| pointer to the imported NavLibraryVersion vector (NavigationLib)
	.set G_IMPORT_NOPT, G_IMPORT_NVER + 4	| pointer to the imported NavGetDefaultDialogOptions vector
	.set G_IMPORT_NDISP, G_IMPORT_NOPT + 4	| pointer to the imported NavDisposeReply vector
	.set QD_OFF, G_IMPORT_NDISP + 4	| the QuickDraw globals that InitGraf fills (cfm_qd.h: 130 bytes, thePort last), kept above A5 so that no offset below moves
	.set QD_SPAN, 132		| 4-aligned
	.set QD_THEPORT, QD_OFF + 126	| the address InitGraf is given
	.set ABOVE_A5, QD_OFF + QD_SPAN
	.set DATA_SIZE, BELOW_A5 + ABOVE_A5

| What main computes (all values are ours).
	.set XOR_A, 0x0F0F0F0F
	.set XOR_B, 0x00FF00FF
	.set XOR_RESULT, 0x0FF00FF0	| _BitXor, a Toolbox trap with a Pascal frame
	.set SEG1_VALUE, 0x1111		| seg1_base
	.set SEG2_ADD, 0x2222
	.set SEG2_RESULT, 0x3333	| seg2_value calls seg1_base and adds SEG2_ADD
	.set TRIPLE_ARG, 7
	.set TRIPLE_ARG2, 8
	.set TRIPLE_RESULT, 21
	.set TRIPLE_RESULT2, 24
	.set CB_ARG, 5
	.set CB_RESULT, 11		| callback returns twice its argument plus 1
	.set CB_PROCINFO, 0xF1		| MMM: kCStackBased 1, 4-byte result 3 * 0x10, one 4-byte argument 3 * 0x40
	.set GESTALT_SELECTOR, 0x43463638	| 'CF68'
	.set GESTALT_RESPONSE, 0x600D
	.set GN_PROCINFO, 0x3E0		| MMM: kPascalStackBased 0, 2-byte result 2 * 0x10, two 4-byte arguments 3 * 0x40 + 3 * 0x100
	.set NAV_VERSION, 0x00000100	| NavLibraryVersion: Navigation Services 1.0 (GUESS C139 of the classic layer; plan m68k-a4)
	.set NAV_DEFAULT_FLAGS, 0xE4	| NavGetDefaultDialogOptions: the dialogOptionFlags it gives (GUESS C141)
	.set WIN_TOPLEFT, 0x00640064	| the window's Rect, top and left then bottom and right as words (ours)
	.set WIN_BOTRIGHT, 0x012C012C
	.set PASS_ALL, 0x7FFFF		| main returns this in D0 when every check passed, one bit each

| The routine descriptors (MMM, RoutineDescriptor and RoutineRecord): the A-line instruction, version, flags, then one
| routine record. Byte offsets inside one. RD_ROUTINE_FLAGS is Listing 2-5's kProcDescriptorIsAbsolute (0) +
| kFragmentIsPrepared (0) + kUseNativeISA (4), with ISA kM68kISA (CF9).
	.set RD_MAGIC, 0xAAFE		| _MixedModeMagic
	.set RD_VERSION, 7		| kRoutineDescriptorVersion
	.set RD_PROCINFO, 12
	.set RD_ISA, 17
	.set RD_FLAGS, 18
	.set RD_PROCDESC, 20
	.set RD_ROUTINE_FLAGS, 4
