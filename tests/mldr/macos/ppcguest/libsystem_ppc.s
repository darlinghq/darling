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

	.macro STUBC
	.globl _$0
	.align 2
_$0:
	li $2, $3
	li r0, $1
	sc
	b Lseterr
	blr
	.endmacro

	STUB write, 4
	STUB read, 3
	STUB open, 5
	STUB openat, 463
	STUB close, 6
	STUB unlink, 10
	STUB chdir, 12
	STUB getpid, 20
	STUB getuid, 24
	STUB geteuid, 25
	STUB access, 33
	STUBC kill, 37, r5, 1
	STUB getppid, 39
	STUB dup, 41
	STUB getegid, 43
	STUB getgid, 47
	STUB ioctl, 54
	STUB _exit, 1
	STUB mmap, 197
	STUB munmap, 73
	STUB mprotect, 74
	STUB dup2, 90
	STUB fcntl, 92
	STUBC gettimeofday, 116, r5, 0
	STUB pread, 153
	STUB pwrite, 154
	STUB lseek, 199
	STUB stat, 188   ; the 96-byte struct stat of the ppc SDK (32-bit inode, no birth time)
	STUB fstat, 189
	STUB lstat, 190
	STUB readlink, 58
	STUB umask, 60
	STUB readv, 120
	STUB writev, 121
	STUB rename, 128
	STUB mkdir, 136
	STUB rmdir, 137
	STUB ftruncate, 201
	STUB issetugid, 327
	STUB getentropy, 500

; int pipe(int fds[2]): the kernel returns the descriptors in r3 and r4.
	.globl _pipe
	.align 2
_pipe:
	stw r3, -8(r1)
	li r0, 42
	sc
	b Lseterr
	lwz r5, -8(r1)
	stw r3, 0(r5)
	stw r4, 4(r5)
	li r3, 0
	blr

; int sched_yield(void): Mach trap swtch_pri(0), r0 = -59; a trap returns to the instruction after `sc`.
	.globl _sched_yield
	.align 2
_sched_yield:
	li r3, 0
	li r0, -59
	sc
	li r3, 0
	blr

; char *getcwd(char *buf, size_t size): open("."), fcntl(F_GETPATH) into a local 1024-byte buffer, close, copy out.
; NULL buf (libc would allocate) and size 0 are EINVAL; short size ERANGE.
	.globl _getcwd
	.align 2
_getcwd:
	mflr r0
	stw r0, 8(r1)
	stwu r1, -1120(r1)
	stmw r28, 1088(r1)
	mr r28, r3
	mr r29, r4
	cmpwi r28, 0
	beq Lgetcwd_inval
	cmpwi r29, 0
	beq Lgetcwd_inval
	bcl 20, 31, Lpg
Lpg:
	mflr r3
	addis r3, r3, ha16(Ldot-Lpg)
	addi r3, r3, lo16(Ldot-Lpg)
	li r4, 0
	li r5, 0
	li r0, 5
	sc
	b Lgetcwd_fail
	mr r30, r3
	addi r5, r1, 64
	li r4, 50
	li r0, 92
	sc
	b 1f
	li r31, 0
	b 2f
1:	mr r31, r3
2:	mr r3, r30
	li r0, 6
	sc
	nop
	cmpwi r31, 0
	beq 3f
	mr r3, r31
	b Lgetcwd_fail
3:	addi r5, r1, 64
	li r6, 0
4:	lbzx r7, r5, r6
	addi r6, r6, 1
	cmpwi r7, 0
	bne 4b
	cmplw r6, r29
	bgt Lgetcwd_range
	li r7, 0
5:	lbzx r8, r5, r7
	stbx r8, r28, r7
	addi r7, r7, 1
	cmplw r7, r6
	blt 5b
	mr r3, r28
	b Lgetcwd_out
Lgetcwd_inval:
	li r3, 22
	b Lgetcwd_fail
Lgetcwd_range:
	li r3, 34
Lgetcwd_fail:
	bl Lseterr
	li r3, 0
Lgetcwd_out:
	lmw r28, 1088(r1)
	addi r1, r1, 1120
	lwz r0, 8(r1)
	mtlr r0
	blr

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

; Mach traps translated by ppc_mach.c: negative r0, result in r3, no skip, no CR0.SO.
	.macro MTRAP
	.globl _$0
	.align 2
_$0:
	li r0, $1
	sc
	blr
	.endmacro

	MTRAP vm_allocate, -10
	MTRAP vm_deallocate, -12
	MTRAP mach_port_allocate, -16
	MTRAP mach_port_deallocate, -18
	MTRAP mach_port_mod_refs, -19
	MTRAP mach_port_insert_right, -21
	MTRAP mach_reply_port, -26
	MTRAP mach_task_self, -28
	MTRAP mach_msg, -31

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
Ldot:	.asciz "."
