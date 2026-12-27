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
STUB open, 5     // the mode of a variadic open is the third stack word, where the kernel call reads it
STUB openat, 463
STUB close, 6
STUB unlink, 10
STUB chdir, 12
STUB getpid, 20
STUB getuid, 24
STUB geteuid, 25
STUB access, 33
STUB getppid, 39
STUB dup, 41
STUB getegid, 43
STUB getgid, 47
STUB ioctl, 54
STUB readlink, 58
STUB umask, 60
// exit() is in libc/glue/glue.c on i386: it runs atexit handlers and flushes stdio, then calls _exit
STUB _exit, 1
STUB mmap, 197   // off_t is two words, as for lseek
STUB munmap, 73
STUB mprotect, 74
STUB dup2, 90
STUB fcntl, 92
STUB rename, 128
STUB mkdir, 136
STUB rmdir, 137
STUB pread, 153  // offset is two words
STUB pwrite, 154
STUB lseek, 199  // result is edx:eax
STUB ftruncate, 201 // length is two words
STUB issetugid, 327
STUB stat, 338   // the 108-byte struct stat (64-bit inode, 8-byte fields 4-aligned)
STUB fstat, 339
STUB lstat, 340

// kill(pid, sig): the kernel call takes a third word, 1 for POSIX semantics, that the C prototype lacks.
.globl _kill
.p2align 4
_kill:
	pushl $1
	pushl 12(%esp)       // sig
	pushl 12(%esp)       // pid
	pushl $0             // dummy return slot
	movl $37, %eax
	int $0x80
	leal 16(%esp), %esp  // lea does not touch the carry flag
	jc Lseterr
	ret

// gettimeofday(tv, tz): the kernel call takes a third word, 0 (no mach_absolute_time out-pointer).
.globl _gettimeofday
.p2align 4
_gettimeofday:
	pushl $0
	pushl 12(%esp)       // tz
	pushl 12(%esp)       // tv
	pushl $0             // dummy return slot
	movl $116, %eax
	int $0x80
	leal 16(%esp), %esp
	jc Lseterr
	ret

// int pipe(int fds[2]): the kernel takes no arguments and returns the descriptors in eax and edx.
.globl _pipe
.p2align 4
_pipe:
	movl $42, %eax
	int $0x80
	jc Lseterr
	movl 4(%esp), %ecx
	movl %eax, (%ecx)
	movl %edx, 4(%ecx)
	xorl %eax, %eax
	ret

// char *getcwd(char *buf, size_t size): open("."), fcntl(F_GETPATH) into a local 1024-byte
// buffer, close, copy out. NULL buf (libc would allocate) and size 0 are EINVAL; short size ERANGE.
.globl _getcwd
.p2align 4
_getcwd:
	pushl %ebx
	pushl %esi
	pushl %edi
	pushl %ebp
	subl $1028, %esp     // path buffer, then a slot for errno
	movl 1048(%esp), %ebx
	movl 1052(%esp), %esi
	testl %ebx, %ebx
	jz Lgetcwd_inval
	testl %esi, %esi
	jz Lgetcwd_inval
	call Lpc3
Lpc3:
	popl %eax
	leal Ldot-Lpc3(%eax), %eax
	pushl $0             // mode
	pushl $0             // flags
	pushl %eax
	pushl $0             // dummy return slot
	movl $5, %eax
	int $0x80
	leal 16(%esp), %esp
	jc Lgetcwd_fail
	movl %eax, %edi
	movl %esp, %eax
	pushl %eax           // buffer
	pushl $50
	pushl %edi
	pushl $0
	movl $92, %eax
	int $0x80
	leal 16(%esp), %esp
	movl %eax, 1024(%esp)
	sbbl %ebp, %ebp
	pushl %edi
	pushl $0
	movl $6, %eax
	int $0x80
	leal 8(%esp), %esp
	testl %ebp, %ebp
	jz 1f
	movl 1024(%esp), %eax
	jmp Lgetcwd_fail
1:	xorl %ecx, %ecx
2:	cmpb $0, (%esp,%ecx)
	leal 1(%ecx), %ecx
	jne 2b
	cmpl %esi, %ecx
	ja Lgetcwd_range
	xorl %edx, %edx
3:	movb (%esp,%edx), %al
	movb %al, (%ebx,%edx)
	incl %edx
	cmpl %ecx, %edx
	jb 3b
	movl %ebx, %eax
	jmp Lgetcwd_out
Lgetcwd_inval:
	movl $22, %eax
	jmp Lgetcwd_fail
Lgetcwd_range:
	movl $34, %eax
Lgetcwd_fail:
	call Lseterr
	xorl %eax, %eax
Lgetcwd_out:
	addl $1028, %esp
	popl %ebp
	popl %edi
	popl %esi
	popl %ebx
	ret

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
Ldot:
	.asciz "."
.p2align 2
Lerrno:
	.long 0
