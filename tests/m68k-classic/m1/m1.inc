| SPDX-License-Identifier: GPL-3.0-only
| Constants shared by the CODE segments of the M1 fixture (our own source, GNU as syntax for m68k-elf).
|
| Sources (clean room: public documentation and Darling's own tables only):
|   - the trap words are the ones in tools/classic-gen's generated classic_traps.h (Multiversal defs, MIT):
|     MemoryMgr.yaml NewHandle 0xA122; SegmentLdr.yaml LoadSeg 0xA9F0, ExitToShell 0xA9F4; ResourceMgr.yaml
|     GetResource 0xA9A0; OSUtil.yaml GetTrapAddress 0xA146 and SetTrapAddress 0xA047 with the flag bits 0x200
|     (newTraps) and 0x400 (tool), so the variants used here are GetOSTrapAddress 0xA346, GetToolTrapAddress 0xA746
|     and SetToolTrapAddress 0xA647; OSUtil.yaml:831 SysBeep 0xA9C8; FileMgr.yaml PBHOpen 0xA200, PBClose 0xA001,
|     PBWrite 0xA003, PBHCreate 0xA208 (the register-based File Manager calls _HOpen, _Close, _Write, _HCreate).
|   - the segment, jump table and A5 world layout: Inside Macintosh: Processes, ch. 7 Segment Manager, "The Jump
|     Table", figures 7-2 to 7-4 and the segment header paragraph (offset of the first entry, count). IM calls the
|     entry's offset "from beginning of segment" without saying whether the 4-byte header counts. It does not: the
|     routine is at 4 + offset, so the first routine has offset 0 (Executor src/segment.cpp C_LoadSeg adds offbytes
|     + 4; Retro68 Elf2Mac Object.cc writes 0000 3F3C 0001 A9F0 for a near segment's first entry; both MIT or
|     GPL-3 open source, read as rung 1 provenance).
|   - low-memory addresses: MemErr 0x220, CurrentA5 0x904 (Multiversal MemoryMgr.yaml).
|   - parameter block offsets: Multiversal FileMgr.yaml HIoParam and HFileParam (IM: Files, parameter blocks).

| Trap words.
	.set _NewHandle, 0xA122
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _GetResource, 0xA9A0
	.set _SysBeep, 0xA9C8
	.set _GetOSTrapAddress, 0xA346
	.set _GetToolTrapAddress, 0xA746
	.set _SetToolTrapAddress, 0xA647
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

| Trap numbers (the trap word with the flag bits cleared, bits 0 to 9) for the Trap Manager calls.
	.set TN_SysBeep, 0x1C8		| 0xA9C8
	.set TN_Unimplemented, 0x09F	| 0xA89F
	.set TN_UnnamedOS, 0xFF		| an OS slot no routine uses: absent, so it shares _Unimplemented (L2's policy, GUESS C6)

| Low memory.
	.set LM_MemErr, 0x220
	.set LM_CurrentA5, 0x904

| The jump table: A5 offset of the table (CODE 0 header), 8-byte entries, one per exported routine. A call goes to
| entry + 2 (the first two bytes are the routine's offset, data); the last 6 bytes are what runs.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 3
	.set JT_LENGTH, JT_ENTRIES * 8
	.set JT_SEG1_MAIN, JT_OFFSET + 0 * 8 + 2
	.set JT_SEG2_CHECK, JT_OFFSET + 1 * 8 + 2
	.set JT_SEG3_VALUE, JT_OFFSET + 2 * 8 + 2
	.set JT_FIRST_SEG1, 0 * 8	| the segment header's offset of the first entry, from the start of the table
	.set JT_FIRST_SEG2, 1 * 8
	.set JT_FIRST_SEG3, 2 * 8
	.set HEADER_SIZE, 4
	.set ENTRY_OFFSET, 0		| each segment's one exported routine follows its 4-byte header; offsets start after it

| The A5 world. Application globals below A5; above A5: 32 bytes of application parameters, then the jump table.
	.set G_ORIG_SYSBEEP, -4		| long: the SysBeep address before the patch
	.set G_COUNTER, -6		| word: calls that went through the patch
	.set G_RECORD, -40		| the result record, RECORD_SIZE bytes (-40 to -9)
	.set G_PB, -168			| an HFS parameter block, PB_SIZE bytes (-168 to -41)
	.set BELOW_A5, 168
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The failing _NewHandle asks for 0x7FFFFFF0 bytes, more than the SIZE partition. Plan task M3s caps the total of
| NewHandle and NewPtr allocations at the partition, as the classic heap does, and so guarantees memFullErr (-108).
	.set HUGE_REQUEST, 0x7FFFFFF0

| The result record, written big-endian to the file M1.result.
	.set R_MAGIC, 0			| 'M1R1'
	.set R_STR, 4			| the STR 128 string, length byte then characters, 16 bytes, zero padded
	.set R_COUNTER, 20		| word: SysBeep patch counter
	.set R_MEMERR, 22		| word: MemErr (0x220) after the NewHandle that must fail
	.set R_ABSENT, 24		| word: bit 0 the unnamed OS slot shares _Unimplemented, bit 1 SysBeep does not
	.set R_CHAIN, 26		| word: segment 2's result (it calls segment 3)
	.set R_HANDLE, 28		| word: the marker read back from the allocated handle
	.set R_FLAGS, 30		| word: bit 0 NewHandle ok, bit 1 failing NewHandle consistent, bit 2 STR found
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x4D315231
	.set HANDLE_MARKER, 0x4D31
	.set CHAIN_SEG3, 0x1234		| segment 3's result; segment 2 adds 2

| HFS parameter block fields (HIoParam and HFileParam share the first 24 bytes).
	.set PB_SIZE, 128
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_VREFNUM, 22
	.set IO_REFNUM, 24
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set IO_DIRID, 48
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
