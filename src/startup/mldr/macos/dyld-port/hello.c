/* SPDX-License-Identifier: GPL-3.0-only */
/* A guest with no dependencies: writes through raw svc, returns its first argument's digit as status.
 * dyld calls it as main(argc, argv, envp, apple); 99 means the apple vector did not carry executable_path=. */
static long sc(long n, long a, long b, long c)
{
	register long x0 __asm__("x0") = a, x1 __asm__("x1") = b, x2 __asm__("x2") = c, x16 __asm__("x16") = n;
	__asm__ volatile("svc #0x80" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x16) : "memory", "cc");
	return x0;
}
int start(int argc, char **argv, char **envp, char **apple)
{
	static const char m[] = "hello from dyld\n", key[] = "executable_path=";
	(void)envp;
	for (unsigned i = 0; i < sizeof key - 1; i++)
		if (!apple || !apple[0] || apple[0][i] != key[i]) return 99;
	sc(4, 1, (long)m, sizeof m - 1);
	return argc > 1 ? argv[1][0] - '0' : 0;
}
