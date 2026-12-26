/* SPDX-License-Identifier: GPL-3.0-only */
/* Constructors run before main, the library's first; exit handlers run newest first on return and on exit.
 * Usage: lazy_init_main [exit-code]. */
extern long write(int fd, const void *buf, unsigned long n);
extern void exit(int code);
extern int atexit(void (*fn)(void));
extern int lib_marker(void);
static void say(const char *s) { unsigned long n = 0; while (s[n]) n++; write(1, s, n); }
static void h0(void) { say("exit h0\n"); }
static void h1(void) { say("exit h1\n"); }
static void h2(void) { say("exit h2\n"); }
static void a(void) __attribute__((constructor));
static void a(void) { say("ctor A\n"); atexit(h0); }
static void b(void) __attribute__((constructor));
static void b(void) { say("ctor B\n"); }
int main(int argc, char **argv)
{
	say("main\n");
	if (lib_marker() != 1) exit(9);
	atexit(h1);
	atexit(h2);
	if (argc > 1) exit(argv[1][0] - '0');
	return 4;
}
