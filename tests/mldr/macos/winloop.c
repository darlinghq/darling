/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest for the window allocator: map and unmap in a loop. The area is much smaller than the total mapped, so only an
 * allocator that reuses freed ranges gets through. Exit 97 when a map fails (the round is written to stderr; on
 * x86_64 a bump cursor runs out of the area at round 21), 99 when an unmap fails, 98 when the memory is not usable,
 * 0 when done.
 * x86_64: 40 rounds of 1 GiB; i386 and ppc: 1400 rounds of 1 MiB (areas of about 1 GiB). */
#ifdef __ppc__
#include "ppcguest/sys_ppc.h"
#else
extern void *mmap(void *addr, unsigned long len, int prot, int flags, int fd, long long off);
extern int munmap(void *addr, unsigned long len);
extern void exit(int code);
extern long write(int fd, const void *buf, unsigned long n);
#endif

#ifdef __x86_64__
enum { ROUNDS = 40, LEN = 1 << 30 };
#else
enum { ROUNDS = 1400, LEN = 1 << 20 };
#endif

int main(void)
{
	for (int i = 1; i <= ROUNDS; i++) {
		volatile unsigned char *p = mmap(0, LEN, 3, 0x1002, -1, 0); /* RW, MAP_PRIVATE | MAP_ANON */
		if ((long)p == -1) {
			static char msg[] = "winloop: map failed in round 0000\n";
			msg[29] = (char)('0' + i / 1000 % 10);
			msg[30] = (char)('0' + i / 100 % 10);
			msg[31] = (char)('0' + i / 10 % 10);
			msg[32] = (char)('0' + i % 10);
			write(2, msg, sizeof msg - 1);
			exit(97);
		}
		p[0] = (unsigned char)i;
		p[LEN - 1] = (unsigned char)i;
		if (p[0] != (unsigned char)i || p[LEN - 1] != (unsigned char)i) exit(98);
		if (munmap((void *)p, LEN) != 0) exit(99);
	}
	exit(0);
	return 0;
}
