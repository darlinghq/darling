/* SPDX-License-Identifier: GPL-3.0-only */
/* A guest with a static initializer: while libSystem registers no helpers, dyld refuses it. */
extern long write(int fd, const void *buf, unsigned long n);
extern void exit(int code);
static void init(void) __attribute__((constructor));
static void init(void) { write(1, "ctor\n", 5); }
int main(void)
{
	write(1, "main\n", 5);
	exit(0);
	return 0;
}
