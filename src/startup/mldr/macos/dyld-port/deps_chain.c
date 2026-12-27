/* SPDX-License-Identifier: GPL-3.0-only */
/* A guest that calls four dylibs (two of them one through the other) and the private libSystem.
 * Usage: chain [SECONDS]: prints "chain ok", sleeps SECONDS (decimal) if given, exits 0 if the sum is right, else 3. */
struct ts { long sec, nsec; };
extern long write(int fd, const void *buf, unsigned long n);
extern int nanosleep(const struct ts *req, struct ts *rem);
extern void exit(int code);
extern long a_val(void), c_val(void), d_val(void);

int main(int argc, char **argv)
{
	static const char ok[] = "chain ok\n", bad[] = "chain wrong\n";
	long sum = a_val() + c_val() + d_val(); /* (2 + 40) + 100 + 1000 */
	long n = write(1, sum == 1142 ? ok : bad, sum == 1142 ? sizeof ok - 1 : sizeof bad - 1);
	if (n < 0) exit(4);
	if (argc > 1) {
		struct ts t = { 0, 0 };
		for (const char *p = argv[1]; *p >= '0' && *p <= '9'; p++) t.sec = t.sec * 10 + (*p - '0');
		nanosleep(&t, 0);
	}
	exit(sum == 1142 ? 0 : 3);
	return 0;
}
