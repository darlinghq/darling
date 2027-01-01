/* SPDX-License-Identifier: GPL-3.0-only */
/* x86_64 and i386 guest for the commpage and its slot: commpage read NCPUS | above | store | slot | clock, and on
 * x86_64 near | large | past | times. Exit 12 is success, any other number is the first check that failed; above, store and near must
 * end in the harness's fault (70). */
extern void *mmap(void *addr, unsigned long len, int prot, int flags, int fd, long long off);
extern int munmap(void *addr, unsigned long len);
extern int mprotect(void *addr, unsigned long len, int prot);
extern long write(int fd, const void *buf, unsigned long n);
extern void exit(int code);
extern int *__error(void);
#ifdef __i386__
extern unsigned mach_task_self(void);
extern int vm_allocate(unsigned task, unsigned *addr, unsigned size, int anywhere);
extern int vm_deallocate(unsigned task, unsigned addr, unsigned size);
#define COMM ((volatile unsigned char *)0xffff0000u)
#define SLOT ((char *)0xffff0000u)
#define SIGNATURE "commpage 32-bit"
#else
#define COMM ((volatile unsigned char *)0x7fffffe00000ull) /* redirected by the translated code */
#define SLOT ((char *)0xfffe00000ull)
#define SIGNATURE "commpage 64-bit"
#endif

enum { R = 1, RW = 3, FIXED = 0x1012 /* fixed private anonymous */, ENOMEM_ = 12, EINVAL_ = 22, PAGE = 4096, LEN = 4 * PAGE };

#define CHECK(n, c) do { if (!(c)) exit(n); } while (0)
#define REFUSED(n, call, err) do { *__error() = 0; CHECK(n, (call) == -1 && *__error() == (err)); } while (0)

static long map_at(char *at) { return mmap(at, PAGE, RW, FIXED, -1, 0) == (void *)-1 ? -1 : 0; }

static void read_page(const char *ncpus)
{
	for (int i = 0; i < 16; i++) CHECK(20, COMM[i] == (unsigned char)SIGNATURE[i]);
	CHECK(21, *(volatile unsigned short *)(COMM + 0x1e) == 14);
	CHECK(22, COMM[0x4d] == 12 && COMM[0x4e] == 12);
	int n = 0;
	while (*ncpus) n = 10 * n + *ncpus++ - '0';
	CHECK(23, COMM[0x22] == n && COMM[0x36] == n && COMM[0x34] >= 1 && COMM[0x34] <= n);
	CHECK(24, (*(volatile unsigned *)(COMM + 0x14) & 0x40000000u) != 0); /* kIsTranslated, bit 62 */
	CHECK(25, (*(volatile unsigned *)(COMM + 0x10) & 0x4u) != 0);       /* SSE2 */
	CHECK(26, write(1, (const void *)COMM, 15) == 15);                  /* a host call reads it */
}

typedef unsigned long long u64;
#define WORD32(off) (*(volatile unsigned *)(COMM + (off)))
#define WORD64(off) (*(volatile u64 *)(COMM + (off)))

/* gettimeofday(tv, tz, t): the third word is mach absolute time in nanoseconds. 0 or -errno. */
static long tod(void *tv, int *tz, u64 *t)
{
#ifdef __i386__
	long r = 116;
	register int *second __asm__("ecx") = tz;
	register void *first __asm__("edx") = tv;
	__asm__ volatile("pushl %1; pushl %2; pushl %3; pushl $0; int $0x80; leal 16(%%esp), %%esp; jnc 1f; negl %%eax; 1:"
			 : "+a"(r) : "r"(t), "r"(second), "r"(first) : "cc", "memory");
#else
	long r = 0x2000074;
	register u64 *third __asm__("rdx") = t;
	__asm__ volatile("syscall; jnc 1f; negq %%rax; 1:" : "+a"(r), "+r"(third) : "D"(tv), "S"(tz) : "rcx", "r11", "cc", "memory");
#endif
	return r;
}

/* _mach_absolute_time of libsyscall, from the commpage and the time stamp counter */
static u64 absolute(void)
{
	unsigned gen, lo, hi;
	u64 ns;
	do {
		while (!(gen = WORD32(0x68))) {}
		__asm__ volatile("lfence; rdtsc; lfence" : "=a"(lo), "=d"(hi));
		const u64 d = (((u64)hi << 32 | lo) - WORD64(0x50)) << (WORD32(0x5c) & 31);
		const u64 scale = WORD32(0x58);
		ns = (d >> 32) * scale + ((d & 0xffffffffu) * scale >> 32) + WORD64(0x60);
	} while (WORD32(0x68) != gen);
	return ns;
}

/* The host writes tv, tz, then the third value, and stops with EFAULT at the first bad pointer (the order measured on
 * arm64 macOS). A pointer that crosses into the read-only slot is bad and nothing of that value is written; macOS can
 * leave a part of it (known-issues.md). */
static void order_rows(void)
{
	static unsigned tv[4];
	static int tz[2];
	static u64 t;
	void *const bad = SLOT;
#define FRESH() (tv[0] = 7, tz[0] = 7, t = 7)
	FRESH();
	CHECK(55, tod(bad, tz, &t) == -14 && tz[0] == 7 && t == 7);
	FRESH();
	CHECK(56, tod(tv, bad, &t) == -14 && tv[0] != 7 && t == 7);
	FRESH();
	CHECK(58, tod(tv, tz, bad) == -14 && tv[0] != 7 && tz[0] != 7);
	CHECK(59, tod(0, 0, 0) == 0);
	FRESH();
	CHECK(60, tod(0, tz, &t) == 0 && tz[0] != 7 && t != 7);
	FRESH();
	CHECK(61, tod(tv, 0, &t) == 0 && tv[0] != 7 && t != 7);
	FRESH();
	CHECK(62, tod(tv, tz, 0) == 0 && tv[0] != 7 && tz[0] != 7);
	/* half in a writable guest page, half in the slot */
	CHECK(63, map_at(SLOT - PAGE) == 0);
	volatile unsigned *const half = (unsigned *)(SLOT - 4), *const half_tv = (unsigned *)(SLOT - sizeof(long));
	*half_tv = 7;
	CHECK(64, tod((void *)half_tv, 0, 0) == -14 && *half_tv == 7);
	*half = 7;
	CHECK(65, tod(0, (int *)half, 0) == -14 && *half == 7);
	CHECK(66, tod(0, 0, (u64 *)half) == -14 && *half == 7);
	CHECK(67, munmap(SLOT - PAGE, PAGE) == 0);
}

static void clock_rows(void)
{
	u64 before = 0, after = 0, last = 0;
	for (int i = 0; i < 100; i++) { /* the guest's reading lies between two of the host's */
		CHECK(50, tod(0, 0, &before) == 0);
		const u64 mine = absolute();
		CHECK(51, tod(0, 0, &after) == 0);
		CHECK(52, before <= mine && mine <= after);
	}
	for (int i = 0; i < 1000000; i++) {
		const u64 t = absolute();
		CHECK(53, t >= last);
		last = t;
	}
	CHECK(54, WORD64(0xc8) > 1000000000ull * 1000000); /* boot time, in microseconds */
	order_rows();
	unsigned tv[4] = { 7, 7, 7, 7 };
	int tz[2] = { 7, 7 };
	CHECK(57, tod(tv, tz, &before) == 0 && tv[0] != 7 && tz[0] != 7 && before >= last);
	/* the host was asleep no longer than it is up; tv_sec fits 32 bits until 2106 */
	const u64 now = (u64)tv[0] * 1000000 + tv[sizeof(long) / 4];
	CHECK(68, WORD64(0xc0) <= (now - WORD64(0xc8) + 1000000) * 1000);
}

static void slot(void)
{
	const unsigned char first = COMM[0];
	REFUSED(30, mprotect(SLOT, PAGE, RW), ENOMEM_);
	REFUSED(31, munmap(SLOT, PAGE), EINVAL_);
	REFUSED(32, map_at(SLOT), ENOMEM_);
	REFUSED(33, munmap(SLOT - PAGE, 2 * PAGE), EINVAL_);
	REFUSED(34, map_at(SLOT + LEN - PAGE), ENOMEM_);
	REFUSED(35, munmap(SLOT + LEN - PAGE, 2 * PAGE), EINVAL_);
	CHECK(36, map_at(SLOT - PAGE) == 0 && munmap(SLOT - PAGE, PAGE) == 0);
	CHECK(37, map_at(SLOT + LEN) == 0 && munmap(SLOT + LEN, PAGE) == 0);
#ifdef __i386__
	unsigned at = 0xffff0000u;
	CHECK(38, vm_allocate(mach_task_self(), &at, PAGE, 0) == 1 /* KERN_INVALID_ADDRESS */);
	CHECK(39, vm_deallocate(mach_task_self(), at, PAGE) == 1);
	CHECK(40, vm_deallocate(mach_task_self(), at, 0) == 0);
#else
	REFUSED(41, munmap((void *)COMM, PAGE), EINVAL_); /* the architectural address is not in the window */
	REFUSED(42, mprotect((void *)COMM, PAGE, R), ENOMEM_);
	REFUSED(43, map_at((char *)COMM), ENOMEM_);
#endif
	CHECK(44, COMM[0] == first && first == 'c');
}

int main(int argc, char **argv)
{
	CHECK(2, argc >= 2);
	if (argv[1][0] == 'r') {
		CHECK(2, argc == 3);
		read_page(argv[2]);
	} else if (argv[1][0] == 'a') { /* x86_64: one page up is not redirected; i386: the first free host page */
#ifdef __i386__
		(void)*(volatile char *)(SLOT + LEN);
#else
		(void)COMM[PAGE];
#endif
		exit(3);
#ifndef __i386__
	/* A limit of the redirect (known-issues.md), not how a Mac behaves: the address lies in the page and a Mac reads
	 * it, but the redirect tests the base register and FEX adds a small displacement afterwards. */
	} else if (argv[1][0] == 'n') {
		unsigned long base = 0x7fffffe01000ul, v;
		__asm__ volatile("movq -0x10(%1), %0" : "=r"(v) : "r"(base));
		exit(3);
	} else if (argv[1][0] == 'l') { /* a large displacement is added first: the read works, as on a Mac */
		unsigned long base = 0x7fffffe01000ul, v;
		__asm__ volatile("movq -0xfb0(%1), %0" : "=r"(v) : "r"(base));
		CHECK(46, v != 0 && v == WORD64(0x50));
	} else if (argv[1][0] == 'p') { /* base in the page, displacement past it: never host memory */
		unsigned long base = 0x7fffffe00ff8ul, v;
		__asm__ volatile("movq 8(%1), %0" : "=r"(v) : "r"(base));
		CHECK(45, v == 0); /* the slot's own second page */
		/* a vector load's displacement reaches past the slot: the guest's own memory at that address */
		CHECK(47, map_at(SLOT + LEN) == 0);
		*(volatile unsigned long *)(SLOT + LEN + 0x10) = 0x6775657374ul;
		base = 0x7fffffe00000ul;
		__asm__ volatile("movdqu 0x4010(%1), %%xmm0; movq %%xmm0, %0" : "=r"(v) : "r"(base) : "xmm0");
		CHECK(48, v == 0x6775657374ul);
#endif
	} else if (argv[1][0] == 's' && argv[1][1] == 't') {
		COMM[0] = 1;
		exit(3);
	} else if (argv[1][0] == 't') { /* fex_sandbox.sh: the start values are spoiled, a syscall must repair them */
		CHECK(54, tod(0, 0, 0) == 0 && WORD64(0xc8) > 1000000000ull * 1000000);
		exit(WORD64(0xc0) >= 1000000 ? 12 : 71); /* 71 is right only on a host that never slept */
	} else if (argv[1][0] == 'c') {
		clock_rows();
	} else {
		slot();
	}
	exit(12);
}
