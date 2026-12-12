// SPDX-License-Identifier: GPL-3.0-only
// Private i386 libSystem.B.dylib: raw BSD syscall stubs, no dependencies. `int $0x80`, eax = number, arguments on the
// stack above the return address (which is the dummy slot); on failure the carry flag is set and eax holds errno.
.text
.macro STUB name, num
.globl _\name
.p2align 4
_\name:
	movl $\num, %eax
	int $0x80
	jc Lseterr
	ret
.endm

STUB write, 4
STUB read, 3
STUB open, 5
STUB close, 6
STUB getpid, 20
STUB exit, 1     // no atexit handlers or stdio exist here, so exit and _exit are the same call
STUB _exit, 1
STUB mmap, 197   // off_t is two words, as for lseek
STUB munmap, 73
STUB mprotect, 74
STUB lseek, 199  // result is edx:eax

// select(0,0,0,0,&tv) as a sleep: usec = nsec / 1000, nsec >= 1e9 (unsigned) is EINVAL; `rem`
// is never written and a NULL `req` faults.
.globl _nanosleep
.p2align 4
_nanosleep:
	movl 4(%esp), %ecx
	movl 4(%ecx), %eax
	cmpl $1000000000, %eax
	jae Lnsec_bad
	movl (%ecx), %ecx
	pushl $1000
	xorl %edx, %edx
	divl (%esp)
	pushl %eax           // tv_usec
	pushl %ecx           // tv_sec
	movl %esp, %eax
	pushl %eax           // &tv
	pushl $0
	pushl $0
	pushl $0
	pushl $0
	pushl $0             // dummy return slot
	movl $93, %eax
	int $0x80
	leal 36(%esp), %esp  // lea does not touch the carry flag
	jc Lseterr
	xorl %eax, %eax
	ret
Lnsec_bad:
	movl $22, %eax
	jmp Lseterr

// ld64 wants dyld_stub_binder defined here; nothing calls it under -bind_at_load, so it fails loud.
.globl dyld_stub_binder
.p2align 4
dyld_stub_binder:
	// Nothing in this image resolves lazy binds (guests link -bind_at_load): say so on stderr and exit 71.
	calll 1f
1:	popl %eax
	leal Lnolazy-1b(%eax), %eax
	pushl $(Lnolazy_end - Lnolazy)
	pushl %eax
	pushl $2
	pushl $0
	movl $4, %eax
	int $0x80
	pushl $71
	pushl $0
	movl $1, %eax
	int $0x80
	ud2
Lnolazy:
	.ascii "dyld_stub_binder: lazy binding is not supported\n"
Lnolazy_end:

// Error tail: errno = eax, return -1 (edx too, for the 64-bit lseek result).
.p2align 4
Lseterr:
	call Lpc
Lpc:
	popl %ecx
	movl %eax, Lerrno-Lpc(%ecx)
	movl $-1, %eax
	movl $-1, %edx
	ret

// int *__error(void): the address of errno
.globl ___error
.p2align 4
___error:
	call Lpc2
Lpc2:
	popl %eax
	leal Lerrno-Lpc2(%eax), %eax
	ret

.data
.p2align 2
Lerrno:
	.long 0
