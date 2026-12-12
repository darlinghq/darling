/* SPDX-License-Identifier: GPL-3.0-only */
/* Calls a function the link-time stub promises but libSystem does not have: dyld must fail at the first call. */
extern long write(int fd, const void *buf, unsigned long n);
extern void exit(int code);
extern long not_there(void);
int main(void)
{
	write(1, "before\n", 7);
	not_there();
	write(1, "unreachable\n", 12);
	exit(0);
	return 0;
}
