/* SPDX-License-Identifier: GPL-3.0-only */
/* Binder test guest: imports a function, an exit stub and a data pointer from the test dylib.
 * Built as a PIE executable, so it is slid and its binds land in __DATA_CONST. */
extern long sys_write(long fd, const void *buf, long n);
extern void sys_exit(long code);
extern long (*sys_ptr)(long, const void *, long); /* rebased pointer inside the dylib's __DATA */

void start(void)
{
	static const char msg[] = "hello via binder\n";
	sys_ptr(1, "via rebased data pointer\n", 25);
	sys_write(1, msg, sizeof(msg) - 1);
	sys_exit(0);
}
