/* SPDX-License-Identifier: GPL-3.0-only */
/* x86_64 guest for the fault paths of fex_host that threads make reachable. Run by tests/mldr/macos/mt_run.sh. */
extern void *mmap(void *addr, unsigned long len, int prot, int flags, int fd, long off);
extern int mprotect(void *addr, unsigned long len, int prot);
extern int open(const char *path, int flags, ...);
extern int ftruncate(int fd, long len);
extern int gettimeofday(void *tv, void *tz);
extern void exit(int code);

#define K4 0x1000ul
#define HP (4 * K4) /* arch-lint: not-page */

static int streq(const char *a, const char *b) {
	while (*a && *a == *b) { a++; b++; }
	return *a == *b;
}

/* four 16K-aligned host pages; the second 4K page of the first is closed, which makes that host page mixed */
static unsigned char *mixed(int second_prot) {
	unsigned char *p = (unsigned char *)mmap(0, 5 * HP, 3, 0x1002, -1, 0);
	if ((long)p == -1) exit(2);
	p = (unsigned char *)(((unsigned long)p + HP - 1) & ~(HP - 1));
	if (mprotect(p + K4, K4, second_prot) != 0) exit(3);
	return p;
}

static void lock_add32(unsigned char *p, unsigned v) {
	__asm__ volatile("lock addl %1, (%0)" : : "r"(p), "r"(v) : "memory", "cc");
}

/* locked and plain accesses across a 16-byte boundary, on the mixed page and on a whole one */
static void split(unsigned char *p) {
	unsigned long q = 5, old = 0x100000001ul;
	unsigned x = 7;
	lock_add32(p + 14, 0x10001);
	lock_add32(p + 14, 0x20002);
	if (*(volatile unsigned *)(p + 14) != 0x30003) exit(11);
	__asm__ volatile("lock xaddq %0, (%1)" : "+r"(q) : "r"(p + 28) : "memory", "cc");
	if (q != 0 || *(volatile unsigned long *)(p + 28) != 5) exit(12);
	__asm__ volatile("xchgl %0, (%1)" : "+r"(x) : "r"(p + 46) : "memory");
	if (x != 0 || *(volatile unsigned *)(p + 46) != 7) exit(13);
	*(volatile unsigned long *)(p + 60) = old;
	q = old;
	__asm__ volatile("lock cmpxchgq %2, (%1)" : "+a"(q) : "r"(p + 60), "r"(0x200000002ul) : "memory", "cc");
	if (q != old || *(volatile unsigned long *)(p + 60) != 0x200000002ul) exit(14);
	__asm__ volatile("lock negl (%0)" : : "r"(p + 76 + 2) : "memory", "cc"); /* FEX makes this an exclusive loop */
	__asm__ volatile("lock negl (%0)" : : "r"(p + 94) : "memory", "cc");
	if (*(volatile unsigned *)(p + 78) != 0 || *(volatile unsigned *)(p + 94) != 0) exit(15);
	volatile unsigned long *pair = (volatile unsigned long *)(p + 112);
	unsigned long lo = 1, hi = 3; /* only the high half differs */
	pair[0] = 1;
	pair[1] = 2;
	__asm__ volatile("lock cmpxchg16b (%2)" : "+a"(lo), "+d"(hi) : "r"(pair), "b"(7ul), "c"(8ul) : "memory", "cc");
	if (lo != 1 || hi != 2 || pair[0] != 1 || pair[1] != 2) exit(16);
	__asm__ volatile("lock cmpxchg16b (%2)" : "+a"(lo), "+d"(hi) : "r"(pair), "b"(7ul), "c"(8ul) : "memory", "cc");
	if (pair[0] != 7 || pair[1] != 8) exit(17);
}

#define CHURN_ROUNDS 20000u

/* plain stores, locked increments and vector stores while the host flips or remaps the neighbouring 4K page */
static void churn(unsigned char *p, int kind) {
	volatile unsigned *w = (volatile unsigned *)p;
	for (unsigned i = 1; i <= CHURN_ROUNDS; i++) {
		if (kind == 0) *w = i;
		else if (kind == 1) __asm__ volatile("lock incl (%0)" : : "r"(p) : "memory", "cc");
		else __asm__ volatile("movd %1, %%xmm0\n\tmovdqu %%xmm0, (%0)" : : "r"(p), "r"(i) : "xmm0", "memory");
		if (*w != i) exit(11);
	}
	exit(0);
}

int main(int argc, char **argv) {
	const char *mode = argc > 1 ? argv[1] : "";
	if (streq(mode, "split")) {
		unsigned char *p = mixed(0);
		split(p);
		split(p + HP);
		exit(0);
	}
	if (streq(mode, "split_none") || streq(mode, "split_ro")) { /* the second half is on the closed page */
		lock_add32(mixed(streq(mode, "split_ro")) + K4 - 2, 1);
		exit(41);
	}
	if (streq(mode, "unmix")) {
		unsigned char *p = mixed(0);
		/* a vector store is a plain one in the JIT: an ordered store would be backpatched and hide a wrong decision */
		__asm__ volatile("pcmpeqd %%xmm0, %%xmm0\n\tmovdqu %%xmm0, (%0)" : : "r"(p + 32) : "xmm0", "memory");
		exit(*(volatile unsigned *)(p + 32) == ~0u ? 0 : 11);
	}
	if (streq(mode, "churn_store") || streq(mode, "churn_inc") || streq(mode, "churn_vec"))
		churn(mixed(0), streq(mode, "churn_store") ? 0 : streq(mode, "churn_inc") ? 1 : 2);
	if (streq(mode, "hostwrite")) { /* the harness copy under test writes this page from host code without a pin */
		gettimeofday(mixed(0), 0);
		exit(0);
	}
	if (streq(mode, "trunc_store") || streq(mode, "trunc_load") || streq(mode, "trunc_split")) { /* a shared mapping past the new end of its file */
		int fd = open("mt_trunc.bin", 0x602 /* O_RDWR | O_CREAT | O_TRUNC */, 0600);
		if (fd < 0 || ftruncate(fd, 2 * HP) != 0) exit(4);
		volatile unsigned char *p = (volatile unsigned char *)mmap(0, 2 * HP, 3, 1 /* MAP_SHARED */, fd, 0);
		if ((long)p == -1) exit(5);
		p[HP] = 1;
		if (ftruncate(fd, HP) != 0) exit(6);
		if (streq(mode, "trunc_store")) p[HP + 8] = 2;
		else if (streq(mode, "trunc_load")) (void)p[HP + 8];
		else lock_add32((unsigned char *)p + HP + 14, 1); /* the fault comes from inside the split-lock handler */
		exit(41);
	}
	if (streq(mode, "tso_split")) { /* an ordered store and load across 16 bytes: FEX patches them on the fault */
		volatile unsigned *w = (volatile unsigned *)(mixed(0) + 14);
		*w = 0x11223344;
		exit(*w == 0x11223344 ? 0 : 11);
	}
	if (streq(mode, "eio_protect")) { /* translated code must go although the change of protection "failed" */
		unsigned char *p = mixed(3);
		static const unsigned char ret5[] = { 0xb8, 5, 0, 0, 0, 0xc3 };
		for (unsigned i = 0; i < sizeof ret5; i++) ((volatile unsigned char *)p)[i] = ret5[i];
		if (mprotect(p, HP, 5) != 0) exit(2);
		if (((int (*)(void))p)() != 5) exit(11);
		if (mprotect(p, HP, 0) == 0) exit(12);
		((int (*)(void))p)();
		exit(41);
	}
	return 9;
}
