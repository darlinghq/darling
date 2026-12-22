| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CDEF' 128 of the ppc-cfm Mixed Mode definition fixture (check_cdef_mixedmode_pef.sh): the control definition function of
| tests/m68k-classic/cdef1/cdef.s, written as a PowerPC routine behind a 68K stub, the shape of a fat definition resource ("Inside
| Macintosh: PowerPC System Software", Mixed Mode Manager, "Routine Descriptors"). The code resource is 68K code that, called by the
| Control Manager, makes the transition vector of the PowerPC routine in this resource (its first word the routine's address, the
| second its TOC, which the routine does not use), stores that vector's offset from the descriptor into the descriptor's record, and jumps to the
| descriptor: the 68K emulator reaches the A-line word 0xAAFE of the RoutineDescriptor, which switches to PowerPC with the procedure
| information 0x3BB0 (a Pascal function: result 4 bytes; varCode 2, theControl 4, message 2 and param 4 bytes) and runs the routine
| natively. The routine (the words below; its source is in the comments) counts initCntl (3), drawCntl (0), testCntl (1) and dispCntl (4)
| through the control's reference constant (the counters block of the application, cdef1.inc CNT_*), as cdef.s does, without the
| frame drawing.
	.text
cdef:
	lea tvector(%pc),%a1
	lea ppc(%pc),%a0
	move.l %a0,(%a1)		| the transition vector: the routine's address (its TOC stays 0)
	lea rd(%pc),%a0
	move.l %a1,%d0
	sub.l %a0,%d0			| the vector as an offset from the descriptor (the record's procDescriptor is relative)
	move.l %d0,20(%a0)		| the routine record's procDescriptor
	jmp (%a0)			| the A-line word of the descriptor is executed with the Pascal frame on the stack
	.balign 4
tvector:
	.long 0, 0
rd:					| RoutineDescriptor: goMixedModeTrap, version 7, flags 0, reserved, selectorInfo 0, routineCount 0 (one record)
	.word 0xAAFE
	.byte 7, 0
	.long 0
	.byte 0, 0
	.word 0
	.long 0x00003BB0		| the record: procInfo, reserved, ISA 1 (PowerPC), flags, procDescriptor, reserved, selector
	.byte 0, 1
	.word 5				| kProcDescriptorIsRelative | kUseNativeISA
	.long 0, 0, 0
	.balign 4
ppc:
	| r3 varCode, r4 theControl (a handle), r5 message, r6 param; the result in r3
	.long 0x80e40000		| lwz r7,0(r4)			the control record
	.long 0x81070024		| lwz r8,36(r7)		contrlRfCon: the counters
	.long 0xb0680002		| sth r3,2(r8)			the variation code
	.long 0x7ca50734		| extsh r5,r5
	.long 0x38600000		| li r3,0
	.long 0x2c050003		| cmpwi r5,3
	.long 0x41820020		| beq init
	.long 0x2c050000		| cmpwi r5,0
	.long 0x41820044		| beq draw
	.long 0x2c050001		| cmpwi r5,1
	.long 0x4182005c		| beq test
	.long 0x2c050004		| cmpwi r5,4
	.long 0x41820024		| beq dispose
	.long 0x4e800020		| blr
	.long 0xa1280000		| init: lhz r9,0(r8)
	.long 0x39290001		| addi r9,r9,1
	.long 0xb1280000		| sth r9,0(r8)
	.long 0x3d4000ab		| lis r10,0x00ab
	.long 0x614ac124		| ori r10,r10,0xc124
	.long 0x9147001c		| stw r10,28(r7)		contrlData
	.long 0x4e800020		| blr
	.long 0xa128000c		| dispose: lhz r9,12(r8)
	.long 0x39290001		| addi r9,r9,1
	.long 0xb128000c		| sth r9,12(r8)
	.long 0x4e800020		| blr
	.long 0xa1280004		| draw: lhz r9,4(r8)
	.long 0x39290001		| addi r9,r9,1
	.long 0xb1280004		| sth r9,4(r8)
	.long 0x89270011		| lbz r9,17(r7)		contrlHilite
	.long 0xb1280006		| sth r9,6(r8)
	.long 0xa1270012		| lhz r9,18(r7)		contrlValue
	.long 0xb1280008		| sth r9,8(r8)
	.long 0x4e800020		| blr
	.long 0xa128000a		| test: lhz r9,10(r8)
	.long 0x39290001		| addi r9,r9,1
	.long 0xb128000a		| sth r9,10(r8)
	.long 0x90c80014		| stw r6,20(r8)		the point
	.long 0x7cc98670		| srawi r9,r6,16		v
	.long 0x7cca0734		| extsh r10,r6			h
	.long 0xa9670008		| lha r11,8(r7)		contrlRect
	.long 0x7c095800		| cmpw r9,r11
	.long 0x4180002c		| blt out
	.long 0xa967000c		| lha r11,12(r7)
	.long 0x7c095800		| cmpw r9,r11
	.long 0x40800020		| bge out
	.long 0xa967000a		| lha r11,10(r7)
	.long 0x7c0a5800		| cmpw r10,r11
	.long 0x41800014		| blt out
	.long 0xa967000e		| lha r11,14(r7)
	.long 0x7c0a5800		| cmpw r10,r11
	.long 0x40800008		| bge out
	.long 0x38600005		| li r3,5			a point in contrlRect: part 5
	.long 0x4e800020		| out: blr
