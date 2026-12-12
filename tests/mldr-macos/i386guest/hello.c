/* SPDX-License-Identifier: GPL-3.0-only */
/* i386 guest on the private libSystem. Usage: hello [SECONDS[.TENTHS] [EXIT_CODE]], single digits. */
struct ts { int sec, nsec; };
extern int write(int fd, const void *buf, unsigned long n);
extern int getpid(void);
extern int nanosleep(const struct ts *req, struct ts *rem);
extern int *__error(void);
extern void exit(int code);
extern void _exit(int code);

int main(int argc, char **argv)
{
	static const char msg[] = "hello from the guest\n";
	if (getpid() <= 0) exit(3);
	if (write(99, msg, 1) != -1 || *__error() != 9) exit(4); /* EBADF through the carry-flag path */
	if (write(1, msg, sizeof msg - 1) != (int)sizeof msg - 1) exit(5);
	/* nsec at or above 1e9 is EINVAL, also when it is negative (unsigned compare) */
	struct ts bad[3] = { { 0, 1000000000 }, { 0, -1 }, { 0, -2147483647 - 1 } };
	for (int i = 0; i < 3; i++)
		if (nanosleep(&bad[i], 0) != -1 || *__error() != 22) exit(13 + i); /* EINVAL */
	if (argc > 1) {
		struct ts t = { argv[1][0] - '0', argv[1][1] == '.' ? (argv[1][2] - '0') * 100000000 : 0 };
		if (nanosleep(&t, 0) != 0) exit(6);
	}
	if (argc > 2) _exit(argv[2][0] - '0');
	exit(0);
	return 0;
}
