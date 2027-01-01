/* A freestanding static x86_64 Linux program (no libc, raw `syscall`): the 64-bit counterpart of emu_i386_guest.c,
 * for tests/mldr/emu_x86_64_run. It checks that the shim still runs 64-bit guests: output, anonymous memory,
 * arch_prctl(ARCH_SET_FS) with a %fs segment,
 * getpgrp, and the exit status. */
typedef unsigned long u64;

static long sys3(long n, long a, long b, long c)
{
	long r;
	__asm__ volatile("syscall" : "=a"(r) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
	return r;
}

static void out(const char* s)
{
	long n = 0;
	while (s[n])
		n++;
	sys3(1, 1, (long)s, n);
}

static void hex(u64 v)
{
	char b[19] = "0x0000000000000000";
	for (int i = 0; i < 16; i++)
		b[17 - i] = "0123456789abcdef"[(v >> (4 * i)) & 15];
	out(b);
}

static u64 g_tls[2] = { 0x1122334455667788ull, 0x99aabbccddeeff00ull };

void _start_c(u64* sp)
{
	int failed = 0;
	out("hello from x86_64, argc = ");
	char c[2] = { (char)('0' + sp[0]), 0 };
	out(c);
	out("\n");
	long m;
	{
		long r;
		__asm__ volatile("mov $0x22, %%r10; mov $-1, %%r8; xor %%r9, %%r9; syscall"
		                 : "=a"(r) : "a"(9L), "D"(0L), "S"(4096L), "d"(3L) : "rcx", "r11", "r8", "r9", "r10", "memory");
		m = r;
	}
	out("mmap -> ");
	hex((u64)m);
	out("\n");
	if ((u64)m < (u64)-4095) {
		*(volatile char*)m = 5;
		failed |= *(volatile char*)m != 5;
	} else {
		failed = 1;
	}
	u64 v0, v1;
	failed |= sys3(158, 0x1002 /* ARCH_SET_FS */, (long)g_tls, 0) != 0;
	__asm__ volatile("mov %%fs:0, %0; mov %%fs:8, %1" : "=r"(v0), "=r"(v1));
	out("%fs:0 = ");
	hex(v0);
	out("\n");
	failed |= v0 != g_tls[0] || v1 != g_tls[1];
	// getpgrp (111) has no arm64 number: it must answer as getpgid(0) (121) does
	long pgrp = sys3(111, 0, 0, 0);
	failed |= pgrp < 0 || pgrp != sys3(121, 0, 0, 0);
	out(failed ? "FAILED\n" : "all steps ok\n");
	sys3(231, failed ? 1 : 5, 0, 0);
}

__asm__(".globl _start\n_start:\n\tmov %rsp, %rdi\n\tand $-16, %rsp\n\tcall _start_c\n");
