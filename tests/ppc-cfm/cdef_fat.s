| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CDEF' 128 of the ppc-cfm fat definition fixture (check_cdef_mixedmode_pef.sh): the shape of a fat definition resource, which "Inside
| Macintosh: PowerPC System Software" (Mixed Mode Manager, "Routine Descriptors") describes: a 68K stub that copies a RoutineDescriptor
| with two records over its own first bytes and falls into it. The descriptor's records are a 68K one, whose procDescriptor is relative
| (routineFlags kProcDescriptorIsRelative: an offset from the descriptor, so from the start of the resource) and names the control
| definition function of tests/m68k-classic/cdef1/cdef.s in this resource, and a PowerPC one (flags: the fragment needs preparing; the
| fixture's 68K caller does not select it). The Control Manager calls the stub as 68K code with the Pascal frame on the stack; the
| 68K emulator reaches the descriptor's A-line word 0xAAFE and runs the 68K record's routine at the offset from the descriptor.
	.text
fat:
	bra.s stub
	.space 0x38 - 2			| the descriptor is copied over the first 0x34 bytes, and the stub is out of its way
stub:
	lea fat(%pc),%a1		| destination: the start of the resource
	lea rd(%pc),%a0			| source: the descriptor, 12 bytes of header and two records of 20
	moveq #0x34,%d0
	.word 0xA02E			| _BlockMove
	bra.w fat			| now the descriptor's trap word
	.balign 4
rd:
	.word 0xAAFE
	.byte 7, 0
	.long 0
	.byte 0, 0
	.word 1				| routineCount: one less than the number of records
	.long 0x00003BB0		| a 68K record: procInfo (a Pascal function: result 4; varCode 2, theControl 4, message 2, param 4)
	.byte 0, 0			| reserved, ISA 0 (68K)
	.word 5				| kProcDescriptorIsRelative | kUseNativeISA
	.long cdef - fat, 0, 0
	.long 0x00003BB0		| a PowerPC record: the fragment is not used here
	.byte 0, 1
	.word 7				| kProcDescriptorIsRelative | kFragmentNeedsPreparing | kUseNativeISA
	.long 0, 0, 0
	.balign 4
	.include "cdef.s"
