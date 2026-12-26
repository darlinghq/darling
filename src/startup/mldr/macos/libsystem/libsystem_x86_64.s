// SPDX-License-Identifier: GPL-3.0-only
// Private x86_64 libSystem.B.dylib: raw BSD syscall stubs, no dependencies. rax = 0x2000000 | number,
// arguments rdi rsi rdx r10 r8 r9; on failure the kernel sets the carry flag and returns errno in rax.
.text
.macro STUB name, num
.globl _\name
.p2align 4
_\name:
	movq %rcx, %r10
	movl $(0x2000000 + \num), %eax
	syscall
	jc Lseterr
	ret
.endm

// STUBC: as STUB, but the kernel's argument register \reg is a constant the C prototype lacks.
.macro STUBC name, num, reg, val
.globl _\name
.p2align 4
_\name:
	movl $\val, \reg
	movq %rcx, %r10
	movl $(0x2000000 + \num), %eax
	syscall
	jc Lseterr
	ret
.endm

// Variadic open, openat, fcntl and ioctl need no special stub: the SysV ABI passes variadic arguments in the
// same registers as fixed ones (rdx, rcx, ...), which is where the kernel call wants them.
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
STUBC kill, 37, %edx, 1
STUB getppid, 39
STUB dup, 41
STUB getegid, 43
STUB getgid, 47
STUB ioctl, 54
STUB readlink, 58
STUB umask, 60
// exit() is in libc/glue/glue.c on x86_64: it runs atexit handlers and flushes stdio, then calls _exit
STUB _exit, 1
STUB mmap, 197
STUB munmap, 73
STUB mprotect, 74
STUB dup2, 90
STUB fcntl, 92
STUBC gettimeofday, 116, %edx, 0
STUB getrusage, 117
STUB readv, 120
STUB writev, 121
STUB rename, 128
STUB mkdir, 136
STUB rmdir, 137
STUB utimes, 138
STUB futimes, 139
STUB pread, 153
STUB pwrite, 154
STUB getrlimit, 194
STUB lseek, 199
STUB ftruncate, 201
STUB issetugid, 327
STUB stat, 338   // the 144-byte struct stat (64-bit inode), the layout the host uses and arm64 shares
STUB fstat, 339
STUB lstat, 340
STUB getdirentries64, 344
STUB getentropy, 500

// int pipe(int fds[2]): the kernel returns the descriptors in eax and edx.
.globl _pipe
.p2align 4
_pipe:
	pushq %rdi
	movl $(0x2000000 + 42), %eax
	syscall
	popq %rcx
	jc Lseterr
	movl %eax, (%rcx)
	movl %edx, 4(%rcx)
	xorl %eax, %eax
	ret

// int sched_yield(void): Mach trap swtch_pri(0) (class 1, trap 59); the result is always 0.
.globl _sched_yield
.p2align 4
_sched_yield:
	xorl %edi, %edi
	movl $(0x1000000 + 59), %eax
	syscall
	xorl %eax, %eax
	ret

// char *getcwd(char *buf, size_t size): open("."), fcntl(F_GETPATH) into a local 1024-byte
// buffer, close, copy out. NULL buf (libc would allocate) and size 0 are EINVAL; short size ERANGE.
.globl _getcwd
.p2align 4
_getcwd:
	testq %rdi, %rdi
	jz Lgetcwd_inval
	testq %rsi, %rsi
	jz Lgetcwd_inval
	pushq %rbx
	pushq %r12
	pushq %r13
	pushq %r14
	pushq %r15
	subq $1040, %rsp
	movq %rdi, %rbx
	movq %rsi, %r12
	leaq Ldot(%rip), %rdi
	xorl %esi, %esi
	movl $(0x2000000 + 5), %eax
	syscall
	jc Lgetcwd_fail
	movq %rax, %r13
	movl %r13d, %edi
	movl $50, %esi
	movq %rsp, %rdx
	movl $(0x2000000 + 92), %eax
	syscall
	movq %rax, %r14
	sbbl %r15d, %r15d
	movl %r13d, %edi
	movl $(0x2000000 + 6), %eax
	syscall
	testl %r15d, %r15d
	jz 1f
	movq %r14, %rax
	jmp Lgetcwd_fail
1:	xorl %ecx, %ecx
2:	cmpb $0, (%rsp,%rcx)
	leaq 1(%rcx), %rcx
	jne 2b
	cmpq %r12, %rcx
	ja Lgetcwd_range
	xorl %edx, %edx
3:	movb (%rsp,%rdx), %al
	movb %al, (%rbx,%rdx)
	incq %rdx
	cmpq %rcx, %rdx
	jb 3b
	movq %rbx, %rax
	jmp Lgetcwd_out
Lgetcwd_range:
	movl $34, %eax
Lgetcwd_fail:
	call Lseterr
	xorl %eax, %eax
Lgetcwd_out:
	addq $1040, %rsp
	popq %r15
	popq %r14
	popq %r13
	popq %r12
	popq %rbx
	ret
Lgetcwd_inval:
	movl $22, %eax
	call Lseterr
	xorl %eax, %eax
	ret

// select(0,0,0,0,&tv) as a sleep: usec = nsec / 1000, nsec >= 1e9 (unsigned) is EINVAL; `rem`
// is never written and a NULL `req` faults.
.globl _nanosleep
.p2align 4
_nanosleep:
	movq 8(%rdi), %rax
	movq (%rdi), %rcx
	movabsq $1000000000, %rdx
	cmpq %rdx, %rax
	jae Lnsec_bad
	xorl %edx, %edx
	movl $1000, %esi
	divq %rsi
	subq $16, %rsp
	movq %rcx, (%rsp)
	movq %rax, 8(%rsp)
	movq %rsp, %r8
	xorl %edi, %edi
	xorl %esi, %esi
	xorl %edx, %edx
	xorl %r10d, %r10d
	movl $(0x2000000 + 93), %eax
	syscall
	leaq 16(%rsp), %rsp  // lea does not touch the carry flag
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
	movl $(0x2000000 + 4), %eax
	movl $2, %edi
	leaq Lnolazy(%rip), %rsi
	movl $(Lnolazy_end - Lnolazy), %edx
	syscall
	movl $(0x2000000 + 1), %eax
	movl $71, %edi
	syscall
	ud2
Lnolazy:
	.ascii "dyld_stub_binder: lazy binding is not supported\n"
Lnolazy_end:

// Error tail: errno = eax, return -1.
.p2align 4
Lseterr:
	leaq Lerrno(%rip), %rcx
	movl %eax, (%rcx)
	movq $-1, %rax
	ret

// int *__error(void): the address of errno
.globl ___error
.p2align 4
___error:
	leaq Lerrno(%rip), %rax
	ret

.cstring
Ldot:
	.asciz "."

.data
.p2align 2
Lerrno:
	.long 0
