/* SPDX-License-Identifier: GPL-3.0-only */
/* Portable x86_64 and i386 Mach-O guest testing 4K memory protection inside 16K host pages. */
extern long write(int fd, const void *buf, unsigned long n);
extern void *mmap(void *addr, unsigned long len, int prot, int flags, int fd, long off);
extern int munmap(void *addr, unsigned long len);
extern int mprotect(void *addr, unsigned long len, int prot);
extern void exit(int code);

static int streq(const char *a, const char *b) {
	while (*a && *a == *b) { a++; b++; }
	return *a == *b;
}

static void fail(int code) { exit(code); }

static void touch_rw(volatile unsigned char *p, int val_seed) {
	unsigned i;
	p[0x00] = (unsigned char)val_seed;
	*(volatile unsigned short *)(p + 0x02) = (unsigned short)(0x1200u + val_seed);
	*(volatile unsigned *)(p + 0x04) = 0x55aa0000u + (unsigned)val_seed;
	*(volatile unsigned *)(p + 0x103) = 0xdeadbeefu;
	if (p[0x00] != (unsigned char)val_seed) fail(11);
	if (*(volatile unsigned short *)(p + 0x02) != (unsigned short)(0x1200u + val_seed)) fail(12);
	if (*(volatile unsigned *)(p + 0x04) != 0x55aa0000u + (unsigned)val_seed) fail(13);
	if (*(volatile unsigned *)(p + 0x103) != 0xdeadbeefu) fail(14);
#ifdef __x86_64__
	*(volatile unsigned long long *)(p + 0x08) = 0x0102030405060700ULL + (unsigned)val_seed;
	if (*(volatile unsigned long long *)(p + 0x08) != 0x0102030405060700ULL + (unsigned)val_seed) fail(15);
	{
		typedef long long v2 __attribute__((vector_size(16)));
		v2 v = {0x1122334455667788LL, 0x99aabbccddeeff00LL ^ val_seed}, r = {0, 0};
		__asm__ volatile("movdqu %1, (%0)" :: "r"(p + 0x201), "x"(v) : "memory");
		__asm__ volatile("movdqu (%1), %0" : "=x"(r) : "r"(p + 0x201) : "memory");
		if (r[0] != v[0] || r[1] != v[1]) fail(16);
	}
#endif
	for (i = 0; i < 4; i++) p[0x80 + i] = (unsigned char)('A' + i);
	{
		unsigned a = 10, d = 5, exp = 15, nv = 99, x = 77;
		*(volatile unsigned *)(p + 0x40) = a;
		__asm__ volatile("lock addl %1, (%0)" :: "r"(p + 0x40), "r"(d) : "memory", "cc");
		if (*(volatile unsigned *)(p + 0x40) != 15) fail(17);
		__asm__ volatile("lock cmpxchgl %2, (%1)" : "+a"(exp) : "r"(p + 0x40), "r"(nv) : "memory", "cc");
		if (exp != 15 || *(volatile unsigned *)(p + 0x40) != 99) fail(18);
		__asm__ volatile("xchgl %0, (%1)" : "+r"(x) : "r"(p + 0x40) : "memory");
		if (x != 99 || *(volatile unsigned *)(p + 0x40) != 77) fail(19);
	}
}

static int run_pos(void) {
	unsigned char *p = (unsigned char *)mmap(0, 0x8000, 3, 0x1002, -1, 0);
	unsigned char *m = p + 0x4000;
	if ((unsigned long)p == (unsigned long)-1) return 2;
	m[0x1000] = 0x5a;
	if (mprotect(m + 0x1000, 0x1000, 0) != 0) return 3;

	touch_rw(m + 0x0000, 1);
	touch_rw(m + 0x2000, 2);
	touch_rw(m + 0x3000, 3);
	/* Straddle across RW 4K pages inside mixed H1 (page 2 -> page 3) and H0 -> H1 (uniform -> mixed). */
	*(volatile unsigned long long *)(m + 0x2ffc) = 0x8877665544332211ULL;
	if (*(volatile unsigned long long *)(m + 0x2ffc) != 0x8877665544332211ULL) return 20;
	*(volatile unsigned long long *)(p + 0x3ffc) = 0x0102030405060708ULL;
	if (*(volatile unsigned long long *)(p + 0x3ffc) != 0x0102030405060708ULL) return 21;
	if (write(1, m + 0x0080, 4) != 4) return 22;

	/* Downgrade page 1 from PROT_NONE to PROT_READ: RO read works while RW page 0 writes/locks still work. */
	if (mprotect(m + 0x1000, 0x1000, 1) != 0) return 4;
	if (*(volatile unsigned char *)(m + 0x1000) != 0x5a) return 23;
	touch_rw(m + 0x0000, 4);

	/* Restore page 1 RW and also verify GuardedCodeViews: RX page 0 next to PROT_NONE page 1. */
	if (mprotect(m + 0x1000, 0x1000, 3) != 0) return 5;
	m[0x1000] = 0xc3;
	if (m[0x1000] != 0xc3) return 24;
	{
		unsigned char *code = m + 0x0100;
		code[0] = 0xb8; code[1] = 42; code[2] = 0; code[3] = 0; code[4] = 0; code[5] = 0xc3;
		if (mprotect(m, 0x1000, 5) != 0) return 6;
		if (mprotect(m + 0x1000, 0x1000, 0) != 0) return 7;
		if (((int (*)(void))code)() != 42) return 25;
	}
	if (munmap(p, 0x8000) != 0) return 8;
	return 0;
}

int main(int argc, char **argv) {
	const char *mode = argc > 1 ? argv[1] : "";
	if (streq(mode, "pos")) return run_pos();
	unsigned char *p = (unsigned char *)mmap(0, 0x4000, 3, 0x1002, -1, 0);
	if ((unsigned long)p == (unsigned long)-1) return 2;
	if (streq(mode, "unmapped_4k")) {
		if (munmap(p + 0x1000, 0x1000) != 0) return 3;
		*(volatile unsigned *)(p + 0x1020) = 1;
		return 41;
	}
	int prot = (streq(mode, "ro_store") || streq(mode, "ro_lock")) ? 1 : 0;
	if (mprotect(p + 0x1000, 0x1000, prot) != 0) return 3;
	if (streq(mode, "none_store") || streq(mode, "ro_store")) {
		*(volatile unsigned *)(p + 0x1020) = 1;
	} else if (streq(mode, "none_load")) {
		(void)*(volatile unsigned *)(p + 0x1020);
	} else if (streq(mode, "none_lock") || streq(mode, "ro_lock")) {
		unsigned d = 1;
		__asm__ volatile("lock addl %1, (%0)" :: "r"(p + 0x1020), "r"(d) : "memory", "cc");
	} else if (streq(mode, "straddle_none")) {
		*(volatile unsigned *)(p + 0x0ffe) = 0x12345678u;
#ifdef __x86_64__
	} else if (streq(mode, "none_simd")) {
		typedef long long v2 __attribute__((vector_size(16)));
		v2 v = {1, 2};
		__asm__ volatile("movdqu %1, (%0)" :: "r"(p + 0x1020), "x"(v) : "memory");
#endif
	} else {
		return 9;
	}
	return 41;
}
