/* SPDX-License-Identifier: GPL-3.0-only */
/* A dylib whose initialiser says on descriptor 100 that it started, then waits for a byte on descriptor 101 and says on 100 that it ends. */
extern long read(int, void *, unsigned long);
extern long write(int, const void *, unsigned long);
int ctor_done;
static void run(void) __attribute__((constructor));
static void run(void)
{
	char b;
	write(100, "s", 1);
	read(101, &b, 1);
	write(100, "e", 1);
	ctor_done = 1;
}
