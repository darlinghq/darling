/* SPDX-License-Identifier: GPL-3.0-only */
/* One source, two builds: against the private libSystem (run by the launcher) and against the host
 * libSystem (the D0 reference). Usage: hello [SECONDS[.TENTHS] [EXIT_CODE]], single digits. */
struct ts { long sec, nsec; };
extern long write(int fd, const void *buf, unsigned long n);
extern long getpid(void);
extern int nanosleep(const struct ts *req, struct ts *rem);
extern int *__error(void);
extern void exit(int code);
extern void _exit(int code);

int main(int argc, char **argv)
{
	static const char msg[] = "hello from the guest\n";
	if (getpid() <= 0) exit(3);
	if (write(99, msg, 1) != -1 || *__error() != 9) exit(4); /* EBADF through the carry-flag path */
	if (write(1, msg, sizeof msg - 1) != (long)sizeof msg - 1) exit(5);
	/* the last three have a quotient by 1000 whose low 32 bits are 0 (negative, 2^32*1000, 2^33*1000) */
	struct ts bad[5] = { { 0, 1000000000 }, { 0, -1 }, { 0, -9223370525026287616L }, { 0, 4294967296000L }, { 0, 8589934592000L } };
	for (int i = 0; i < 5; i++)
		if (nanosleep(&bad[i], 0) != -1 || *__error() != 22) exit(13 + i); /* EINVAL */
	if (argc > 1) {
		struct ts t = { argv[1][0] - '0', argv[1][1] == '.' ? (argv[1][2] - '0') * 100000000L : 0 };
		if (nanosleep(&t, 0) != 0) exit(6);
	}
	if (argc > 2) _exit(argv[2][0] - '0');
	exit(0);
	return 0;
}
