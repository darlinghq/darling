; SPDX-License-Identifier: GPL-3.0-only
; Private ppc libSystem.B.dylib: raw BSD syscall stubs, no dependencies. Darwin ppc: r0 = number, r3 up = arguments, `sc`;
; failure returns to the next instruction with CR0.SO set and errno in r3, success one instruction later.
	.text
	.macro STUB
	.globl _$0
	.align 2
_$0:
	li r0, $1
	sc
	b Lseterr
	blr
	.endmacro

	STUB write, 4
	STUB read, 3
	STUB open, 5
	STUB close, 6
	STUB getpid, 20
	STUB exit, 1
	STUB _exit, 1
	STUB mmap, 197
	STUB munmap, 73
	STUB mprotect, 74
	STUB lseek, 199

; nanosleep(req, rem) as select(0, 0, 0, 0, &tv): usec = nsec / 1000, nsec >= 1e9 (unsigned) is EINVAL.
	.globl _nanosleep
	.align 2
_nanosleep:
	lwz r4, 0(r3)
	lwz r5, 4(r3)
	lis r6, 0x3b9a
	ori r6, r6, 0xca00
	cmplw r5, r6
	bge Lnsec_bad
	li r6, 1000
	divwu r5, r5, r6
	stwu r1, -48(r1)
	stw r4, 24(r1)
	stw r5, 28(r1)
	addi r7, r1, 24
	li r3, 0
	li r4, 0
	li r5, 0
	li r6, 0
	li r0, 93
	sc
	b Lsel_err
	addi r1, r1, 48
	li r3, 0
	blr
Lsel_err:
	addi r1, r1, 48
	b Lseterr
Lnsec_bad:
	li r3, 22
	b Lseterr

; errno = r3, return -1 (also as the high and low words of an off_t). r11 and r12 are volatile; LR is kept.
	.align 2
Lseterr:
	mflr r12
	bcl 20, 31, Lpb1
Lpb1:
	mflr r11
	mtlr r12
	addis r11, r11, ha16(Ltab+20-Lpb1)
	lwz r11, lo16(Ltab+20-Lpb1)(r11)
	stw r3, 0(r11)
	li r3, -1
	li r4, -1
	blr

; int *__error(void): the address of errno, from cell 3 of a pointer table that dyld info rebases in runs (cells 3 to 5, after a gap)
	.globl ___error
	.align 2
___error:
	mflr r12
	bcl 20, 31, Lpb2
Lpb2:
	mflr r3
	mtlr r12
	addis r3, r3, ha16(Ltab+12-Lpb2)
	lwz r3, lo16(Ltab+12-Lpb2)(r3)
	blr

	.data
	.align 2
Ltab:	.long Lerrno
	.long 0, 0
	.long Lerrno, Lerrno, Lerrno
Lerrno:	.long 0
