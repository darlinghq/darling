/* SPDX-License-Identifier: GPL-3.0-only */
/* i386 guest whose bind stream ld64 ends without DONE (its length is a multiple of 4 as written): the binder's end rule needs it. */
extern int write(int fd, const void *buf, unsigned long n);
extern int close(int fd);
extern void exit(int code);

int main(void)
{
	close(99);
	write(1, "nodone ok\n", 10);
	exit(0);
	return 0;
}
