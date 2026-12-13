/* SPDX-License-Identifier: GPL-3.0-only */
/* x86_64 guest: misaligned movl/movq/movdqu stores and loads, and locked read-modify-writes, into an anonymous and a shared file mapping, in a page and across 4K and 16K
 * boundaries. x86 allows all of them; the arm64 JIT must not turn one into SIGBUS. Usage: unalign FILE (at least 64K, read-write). */
extern long write(int fd, const void *buf, unsigned long n);
extern int open(const char *path, int flags, ...);
extern void *mmap(void *addr, unsigned long len, int prot, int flags, int fd, long off);
extern long pread(int fd, void *buf, unsigned long n, long off);
extern void exit(int code);

typedef long long v2 __attribute__((vector_size(16)));
static int bad;

static void say(const char *s)
{
	unsigned long n = 0;
	while (s[n]) n++;
	write(2, s, n);
}

static unsigned char pat(unsigned seed, unsigned i) { return (unsigned char)(seed * 131u + i * 7u + 1u); }

/* one store and one load of n bytes (4, 8 or 16) at p; both go through the real instruction */
static void st(unsigned char *p, unsigned n, const unsigned char *v)
{
	if (n == 4) __asm__ volatile("movl %1, (%0)" ::"r"(p), "r"(*(const unsigned *)v) : "memory");
	else if (n == 8) __asm__ volatile("movq %1, (%0)" ::"r"(p), "r"(*(const unsigned long long *)v) : "memory");
	else __asm__ volatile("movdqu %1, (%0)" ::"r"(p), "x"(*(const v2 *)v) : "memory");
}

static void ld(const unsigned char *p, unsigned n, unsigned char *v)
{
	if (n == 4) __asm__ volatile("movl (%1), %0" : "=r"(*(unsigned *)v) : "r"(p) : "memory");
	else if (n == 8) __asm__ volatile("movq (%1), %0" : "=r"(*(unsigned long long *)v) : "r"(p) : "memory");
	else __asm__ volatile("movdqu (%1), %0" : "=x"(*(v2 *)v) : "r"(p) : "memory");
}

static void one(unsigned char *m, unsigned off, unsigned n, unsigned seed)
{
	unsigned char v[16] __attribute__((aligned(16))), r[16] __attribute__((aligned(16)));
	unsigned i;
	for (i = 0; i < 16; i++) v[i] = r[i] = pat(seed, i);
	st(m + off, n, v);
	for (i = 0; i < n; i++) /* bytewise, so only the store can be wrong */
		if (m[off + i] != v[i]) bad++;
	for (i = 0; i < n; i++) m[off + i] = pat(seed + 1, i);
	for (i = 0; i < 16; i++) r[i] = 0;
	ld(m + off, n, r); /* the load of bytes written bytewise */
	for (i = 0; i < n; i++)
		if (r[i] != pat(seed + 1, i)) bad++;
}

static void sweep(unsigned char *m, unsigned seed)
{
	static const unsigned sz[3] = {4, 8, 16}, mod[6] = {1, 2, 3, 4, 5, 7};
	unsigned s, k, d, b;
	for (s = 0; s < 3; s++) {
		for (k = 0; k < 6; k++) one(m, 0x2000 + 0x40 + mod[k], sz[s], seed++);
		for (b = 0x1000; b <= 0x4000; b += 0x3000) /* 4K and 16K page boundaries */
			for (d = 1; d < sz[s]; d++) one(m, b - d, sz[s], seed++);
	}
}

#define CHK(c) do { if (!(c)) bad++; } while (0)

/* locked and exchanging read-modify-writes: the JIT emulates misaligned ones with CAS or LL/SC pairs, not a plain access */
static void locks(unsigned char *m)
{
	unsigned char *p = m + 0x2001, *q = m + 0x3003, *line = m + 0x2000 + 62, *k16 = m + 0x4000 - 2, *k4 = m + 0x1000 - 2;
	unsigned r, a, nv, x;
	unsigned long l, la, ln;
	*(unsigned *)p = 10;
	r = 5;
	__asm__ volatile("lock xaddl %0, (%1)" : "+r"(r) : "r"(p) : "memory", "cc");
	CHK(r == 10 && *(unsigned *)p == 15);
	*(unsigned long *)q = 100;
	l = 7;
	__asm__ volatile("lock xaddq %0, (%1)" : "+r"(l) : "r"(q) : "memory", "cc");
	CHK(l == 100 && *(unsigned long *)q == 107);
	a = 15, nv = 99;
	__asm__ volatile("lock cmpxchgl %2, (%1)" : "+a"(a) : "r"(p), "r"(nv) : "memory", "cc");
	CHK(*(unsigned *)p == 99);
	la = 107, ln = 5;
	__asm__ volatile("lock cmpxchgq %2, (%1)" : "+a"(la) : "r"(q), "r"(ln) : "memory", "cc");
	CHK(*(unsigned long *)q == 5);
	x = 77;
	__asm__ volatile("xchgl %0, (%1)" : "+r"(x) : "r"(p) : "memory");
	CHK(x == 99 && *(unsigned *)p == 77);
	*(unsigned *)line = 1, r = 1; /* split across a 64-byte line */
	__asm__ volatile("lock xaddl %0, (%1)" : "+r"(r) : "r"(line) : "memory", "cc");
	CHK(r == 1 && *(unsigned *)line == 2);
	*(unsigned *)k16 = 1, r = 1; /* across a 16K page */
	__asm__ volatile("lock xaddl %0, (%1)" : "+r"(r) : "r"(k16) : "memory", "cc");
	CHK(r == 1 && *(unsigned *)k16 == 2);
	*(unsigned *)k4 = 1, r = 1; /* across a 4K page */
	__asm__ volatile("lock addl %0, (%1)" ::"r"(r), "r"(k4) : "memory", "cc");
	CHK(*(unsigned *)k4 == 2);
	__asm__ volatile("lock incl (%0)" ::"r"(k4) : "memory", "cc");
	CHK(*(unsigned *)k4 == 3);
	__asm__ volatile("lock orl $0x100, (%0)" ::"r"(k4) : "memory", "cc");
	CHK(*(unsigned *)k4 == 0x103);
}

int main(int argc, char **argv)
{
	unsigned char *a, *f;
	int fd;
	unsigned char ib[9];
	if (argc < 2) exit(2);
	a = mmap(0, 0x10000, 3, 0x1002, -1, 0); /* PROT_READ|WRITE, MAP_PRIVATE|MAP_ANON */
	fd = open(argv[1], 2);
	f = mmap(0, 0x10000, 3, 1, fd, 0); /* MAP_SHARED */
	if ((long)a == -1 || fd < 0 || (long)f == -1) exit(3);
	sweep(a, 10);
	sweep(f, 500);
	locks(a);
	locks(f);
	/* the store a compiler makes for a packed 8-byte field set to 1: movq $1, 0x4c(%rax) */
	__asm__ volatile("movq $1, 0x4c(%0)" ::"r"(f) : "memory");
	__asm__ volatile("movl $2, 0x51(%0)" ::"r"(f) : "memory");
	pread(fd, ib, 9, 0x4c); /* 01 00 00 00 00 02 00 00 00 */
	if (ib[0] != 1 || ib[5] != 2 || ib[1] | ib[2] | ib[3] | ib[4] | ib[6] | ib[7] | ib[8]) bad++;
	if (bad) {
		say("unalign: FAIL\n");
		exit(1);
	}
	say("unalign: ok\n");
	exit(0);
	return 0;
}
