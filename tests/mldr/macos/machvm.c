/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest for the window allocator on the Mach path (i386: vm_allocate through libSystem; ppc: the Mach traps -10 and -12):
 * vm_allocate and the BSD mmap share one allocator, so they never overlap, a vm_deallocate range is reused by the next
 * mmap, and a fixed vm_allocate page is never handed out later. Exit 0, or 10 + the failed step. */
#ifdef __ppc__
#include "ppcguest/sys_ppc.h"
#else
extern void *mmap(void *addr, unsigned long len, int prot, int flags, int fd, long long off);
extern void exit(int code);
extern unsigned mach_task_self(void);
extern int vm_allocate(unsigned task, unsigned *addr, unsigned size, int flags);
extern int vm_deallocate(unsigned task, unsigned addr, unsigned size);
#endif

enum { PAGE = 4096, RW = 3, ANON_PRIV = 0x1002 };

#ifdef __ppc__
static long trap(long n, long a, long b, long c, long d) /* Mach trap: r0 = -n, r3..r6; execution resumes after the nop */
{
	register long r0 __asm__("r0") = -n;
	register long r3 __asm__("r3") = a, r4 __asm__("r4") = b, r5 __asm__("r5") = c, r6 __asm__("r6") = d;
	__asm__ volatile("sc\n\tnop" : "+r"(r3) : "r"(r0), "r"(r4), "r"(r5), "r"(r6) : "memory", "cc", "r7", "r8", "r9", "r10", "r11", "r12");
	return r3;
}
static int vm_allocate(unsigned task, unsigned *addr, unsigned size, int anywhere) { return (int)trap(10, (long)task, (long)addr, (long)size, anywhere); }
static int vm_deallocate(unsigned task, unsigned addr, unsigned size) { return (int)trap(12, (long)task, (long)addr, (long)size, 0); }
static unsigned mach_task_self(void) { return (unsigned)trap(28, 0, 0, 0, 0); }
#endif

static unsigned char *anon(unsigned len) { return mmap(0, len, RW, ANON_PRIV, -1, 0); }

int main(void)
{
	const unsigned t = mach_task_self();
	unsigned a = 0;
	if (vm_allocate(t, &a, 3 * PAGE, 1) != 0 || !a) exit(11);
	unsigned char *p = anon(PAGE);
	if ((long)p == -1) exit(12);
	if ((unsigned long)p < a + 3 * PAGE && (unsigned long)p + PAGE > a) exit(13); /* overlaps the vm_allocate range */
	((volatile unsigned char *)a)[0] = 1;
	if (vm_deallocate(t, a, 3 * PAGE) != 0) exit(14);
	unsigned char *q = anon(3 * PAGE);
	if ((unsigned long)q != a) exit(15); /* the freed range is the first fit again */
	if (vm_deallocate(t, (unsigned)(unsigned long)q, 3 * PAGE) != 0) exit(16);
	unsigned fx = a + 40 * PAGE;
	if (vm_allocate(t, &fx, PAGE, 0) != 0 || fx != a + 40 * PAGE) exit(17);
	for (int i = 0; i < 200; i++) {
		unsigned char *m = anon(PAGE);
		if ((long)m == -1) exit(18);
		if ((unsigned long)m == fx) exit(19);
	}
	exit(0);
	return 0;
}
