/* SPDX-License-Identifier: GPL-3.0-only */
/* i386 PIE guest: rebased and bound pointers separated by gaps, so ld64 emits the scaled-skip opcodes of both streams. */
extern int write(int fd, const void *buf, unsigned long n);
extern int getpid(void);
extern int *__error(void);
extern void exit(int code);

static int a, b;
void *rb[5] = { &a, 0, &b, 0, &a };                                /* rebased, with gaps */
void *bd[5] = { (void *)exit, 0, (void *)getpid, 0, (void *)write }; /* bound, with gaps */

int main(void)
{
	if (rb[0] != &a || rb[1] || rb[2] != &b || rb[3] || rb[4] != &a) exit(2);
	if (bd[1] || bd[3]) exit(3);
	if (((int (*)(void))bd[2])() != getpid()) exit(4);
	if (((int (*)(int, const void *, unsigned long))bd[4])(1, "ptrs ok\n", 8) != 8) exit(6);
	if (*__error() != 0) exit(5);
	exit(0);
	return 0;
}
