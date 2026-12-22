// SPDX-License-Identifier: GPL-3.0-only
// Private libSystem.B.dylib: raw BSD syscall stubs, no dependencies. Syscall number in x16,
// `svc #0x80`; on failure the kernel sets the carry flag (b.cs) and returns errno in x0.
.text
.macro STUB name, num
.globl _\name
.p2align 2
_\name:
	mov x16, #\num
	svc #0x80
	b.cs Lseterr
	ret
.endm

// STUBV: variadic call, the arm64 Darwin ABI puts every variadic argument on the stack, so the
// kernel's argument register \reg is loaded from [sp] (junk, ignored by the kernel, if not passed).
.macro STUBV name, num, reg
.globl _\name
.p2align 2
_\name:
	ldr \reg, [sp]
	mov x16, #\num
	svc #0x80
	b.cs Lseterr
	ret
.endm

// STUBC: as STUB, but the kernel's argument register \reg is a constant the C prototype lacks.
.macro STUBC name, num, reg, val
.globl _\name
.p2align 2
_\name:
	mov \reg, #\val
	mov x16, #\num
	svc #0x80
	b.cs Lseterr
	ret
.endm

STUB write, 4
STUB getpid, 20
STUB exit, 1     // no atexit handlers or stdio exist here, so exit and _exit are the same call
STUB _exit, 1
STUB read, 3
STUBV open, 5, x2
STUBV openat, 463, x3
STUB close, 6
STUB unlink, 10
STUB chdir, 12
STUB getuid, 24
STUB geteuid, 25
STUB access, 33
STUBC kill, 37, x2, 1
STUB getppid, 39
STUB dup, 41
STUB getegid, 43
STUB getgid, 47
STUBV ioctl, 54, x2
STUB munmap, 73
STUB mprotect, 74
STUB dup2, 90
STUBV fcntl, 92, x2
STUBC gettimeofday, 116, x2, 0
STUB pread, 153
STUB pwrite, 154
STUB lseek, 199
STUB stat, 338   // the 144-byte struct stat (64-bit inode), the layout the host uses on arm64
STUB fstat, 339
STUB lstat, 340

// mmap, as the host's unix03 wrapper: MAP_UNIX03 (0x40000) is ORed into the flags, so the kernel rejects flags
// with neither MAP_PRIVATE nor MAP_SHARED and a misaligned offset. EINVAL for length 0 is kept from before.
.globl _mmap
.p2align 2
_mmap:
	cbnz x1, 1f
	mov x0, #22
	b Lseterr
1:	orr w3, w3, #0x40000
	mov x16, #197
	svc #0x80
	b.cs Lseterr
	ret

// int pipe(int fds[2]): the kernel returns both descriptors, in x0 and x1.
.globl _pipe
.p2align 2
_pipe:
	mov x2, x0
	mov x16, #42
	svc #0x80
	b.cs Lseterr
	stp w0, w1, [x2]
	mov x0, #0
	ret

// int sched_yield(void): Mach trap swtch_pri(0) (x16 negative, no carry flag); result is always 0.
.globl _sched_yield
.p2align 2
_sched_yield:
	mov x0, #0
	mov x16, #-59
	svc #0x80
	mov x0, #0
	ret

// char *getcwd(char *buf, size_t size): open("."), fcntl(F_GETPATH) into a local 1024-byte
// buffer, close, copy out. NULL buf (libc would allocate) and size 0 are EINVAL; short size ERANGE.
.globl _getcwd
.p2align 2
_getcwd:
	cbz x0, Lgetcwd_inval
	cbz x1, Lgetcwd_inval
	sub sp, sp, #1088
	stp x29, x30, [sp]
	stp x19, x20, [sp, #16]
	stp x21, x22, [sp, #32]
	str x23, [sp, #48]
	mov x19, x0
	mov x20, x1
	adrp x0, Ldot@PAGE
	add x0, x0, Ldot@PAGEOFF
	mov x1, #0
	mov x16, #5
	svc #0x80
	b.cs Lgetcwd_fail
	mov x21, x0
	add x2, sp, #64
	mov x1, #50
	mov x16, #92
	svc #0x80
	cset w22, cs
	mov x23, x0
	mov x0, x21
	mov x16, #6
	svc #0x80
	cbz w22, 1f
	mov x0, x23
	b Lgetcwd_fail
1:	add x1, sp, #64
	mov x2, #0
2:	ldrb w3, [x1, x2]
	add x2, x2, #1
	cbnz w3, 2b
	cmp x2, x20
	b.hi Lgetcwd_range
	mov x3, #0
3:	ldrb w4, [x1, x3]
	strb w4, [x19, x3]
	add x3, x3, #1
	cmp x3, x2
	b.lo 3b
	mov x0, x19
	b Lgetcwd_out
Lgetcwd_range:
	mov x0, #34
Lgetcwd_fail:
	bl Lseterr
	mov x0, #0
Lgetcwd_out:
	ldp x29, x30, [sp]
	ldp x19, x20, [sp, #16]
	ldp x21, x22, [sp, #32]
	ldr x23, [sp, #48]
	add sp, sp, #1088
	ret
Lgetcwd_inval:
	str x30, [sp, #-16]!
	mov x0, #22
	bl Lseterr
	mov x0, #0
	ldr x30, [sp], #16
	ret


// select(0,0,0,0,&tv) as a sleep: usec = nsec / 1000, nsec >= 1e9 (unsigned) is EINVAL; `rem`
// is never written and a NULL `req` faults.
.globl _nanosleep
.p2align 2
_nanosleep:
	ldp x2, x3, [x0]
	mov x4, #0xca00
	movk x4, #0x3b9a, lsl #16
	cmp x3, x4
	b.hs Lnsec_bad
	sub sp, sp, #16
	mov x4, #1000
	udiv x3, x3, x4
	stp x2, x3, [sp]
	mov x4, sp
	mov x0, #0
	mov x1, #0
	mov x2, #0
	mov x3, #0
	mov x16, #93
	svc #0x80
	add sp, sp, #16  // does not touch the carry flag
	b.cs Lseterr
	mov x0, #0
	ret
Lnsec_bad:
	mov x0, #22
	b Lseterr

// ld64 wants dyld_stub_binder defined here; nothing calls it under -bind_at_load, so it traps.
.globl dyld_stub_binder
.p2align 2
dyld_stub_binder:
	brk #0

// Error tail: errno = x0, return -1.
.p2align 2
Lseterr:
	adrp x1, Lerrno@PAGE
	add x1, x1, Lerrno@PAGEOFF
	str w0, [x1]
	mov x0, #-1
	ret

// int *__error(void): the address of errno
.globl ___error
.p2align 2
___error:
	adrp x0, Lerrno@PAGE
	add x0, x0, Lerrno@PAGEOFF
	ret

.cstring
Ldot:
	.asciz "."

.data
.p2align 2
Lerrno:
	.long 0
