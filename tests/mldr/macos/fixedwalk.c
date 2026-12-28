/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest for the window allocator: one page the guest placed itself inside the area, then 70000 anonymous maps of 4 KiB.
 * None may land on it or fail. Exit 92 when a map fails (a bump cursor walks into the page: EEXIST), 93 when one
 * returns the placed page, 5 when the placement itself fails, 0 when done. The page is placed with MAP_FIXED, and on
 * ppc, which refuses MAP_FIXED, with a fixed vm_allocate. */
#ifdef __ppc__
#include "ppcguest/sys_ppc.h"
#else
extern void *mmap(void *addr, unsigned long len, int prot, int flags, int fd, long long off);
extern int munmap(void *addr, unsigned long len);
extern void exit(int code);
#endif

enum { PAGE = 4096, RW = 3, ANON_PRIV = 0x1002, FIXED = 0x10, N = 70000 };

#ifdef __ppc__
static long trap(long n, long a, long b, long c, long d) /* Mach trap: r0 = -n, r3..r6; execution resumes after the nop */
{
	register long r0 __asm__("r0") = -n;
	register long r3 __asm__("r3") = a, r4 __asm__("r4") = b, r5 __asm__("r5") = c, r6 __asm__("r6") = d;
	__asm__ volatile("sc\n\tnop" : "+r"(r3) : "r"(r0), "r"(r4), "r"(r5), "r"(r6) : "memory", "cc", "r7", "r8", "r9", "r10", "r11", "r12");
	return r3;
}
#endif

int main(void)
{
	unsigned char *a = mmap(0, PAGE, RW, ANON_PRIV, -1, 0); /* where the area starts */
	if ((long)a == -1 || munmap(a, PAGE) != 0) exit(5);
	unsigned char *fx = a + 3 * PAGE;
#ifdef __ppc__
	unsigned *where = (unsigned *)mmap(0, PAGE, RW, ANON_PRIV, -1, 0); /* vm_allocate's in/out address */
	if ((long)where == -1) exit(5);
	*where = (unsigned)(unsigned long)fx;
	if (trap(10, trap(28, 0, 0, 0, 0), (long)where, PAGE, 0) != 0 || *where != (unsigned)(unsigned long)fx) exit(5);
#else
	if (mmap(fx, PAGE, RW, ANON_PRIV | FIXED, -1, 0) != fx) exit(5);
#endif
	fx[0] = 1;
	for (int i = 0; i < N; i++) {
		unsigned char *p = mmap(0, PAGE, RW, ANON_PRIV, -1, 0);
		if ((long)p == -1) exit(92);
		if (p == fx) exit(93);
		p[0] = 2;
	}
	exit(fx[0] == 1 ? 0 : 94);
	return 0;
}
