/* SPDX-License-Identifier: GPL-3.0-only */
/* x86_64 and i386 guest for the commpage and its slot: commpage read NCPUS | above | store | slot | near | past. Exit 12 is success,
 * any other number is the first check that failed; above, store and near must end in the harness's fault (70). */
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
	/* The limit of the redirect (known-issues.md): it tests the base register, before the displacement is added. */
	} else if (argv[1][0] == 'n') { /* base past the page, displacement into it: not redirected */
		unsigned long base = 0x7fffffe01000ul, v;
		__asm__ volatile("movq -0xfb0(%1), %0" : "=r"(v) : "r"(base));
		exit(3);
	} else if (argv[1][0] == 'p') { /* base in the page, displacement past it: the slot's second page, zeros */
		unsigned long base = 0x7fffffe00000ul, v;
		__asm__ volatile("movq 0x1000(%1), %0" : "=r"(v) : "r"(base));
		CHECK(45, v == 0);
#endif
	} else if (argv[1][0] == 's' && argv[1][1] == 't') {
		COMM[0] = 1;
		exit(3);
	} else {
		slot();
	}
	exit(12);
}
