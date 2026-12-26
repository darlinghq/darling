/* SPDX-License-Identifier: GPL-3.0-only */
/* Checks only our libSystem can make: the program variables dyld hands to main and to the initialiser, the stack guard, the heap's
 * fail-loud paths. Built with -fstack-protector-all. Usage: libc_ours MODE (see the table in main). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char ***_NSGetEnviron(void);
extern char ***_NSGetArgv(void);
extern char **_NSGetProgname(void);
extern int _NSGetExecutablePath(char *, unsigned *);
extern char *__progname;
extern unsigned long __stack_chk_guard;
extern unsigned long malloc_size(const void *);

static __attribute__((noinline)) int smash(int n)
{
	char b[16];
	memset(b, 'A', (size_t)n);
	return b[3];
}

int main(int argc, char **argv, char **envp, char **apple)
{
	const char *mode = argc > 1 ? argv[1] : "vars";
	if (!strcmp(mode, "vars")) {
		char path[1024];
		unsigned size = sizeof path;
		int ok_path = _NSGetExecutablePath(path, &size) == 0 && strlen(path) >= 10 && !strcmp(path + strlen(path) - 10, "/libc_ours");
		unsigned small = 3;
		unsigned exact = (unsigned)strlen(path) + 1, one_less = exact - 1;
		char tight[1024];
		int fits = _NSGetExecutablePath(tight, &exact) == 0 && !strcmp(tight, path);
		int short_ = _NSGetExecutablePath(tight, &one_less) == -1 && one_less == (unsigned)strlen(path) + 1;
		printf("exec path boundary: exact fit %d, one byte short %d\n", fits, short_);
		printf("envp is environ %d, _NSGetEnviron %d, argv %d, apple %d, progname %d %d, exec path %d, small buffer %d needs %u, guard nonzero %d\n",
			envp == environ, *_NSGetEnviron() == envp, *_NSGetArgv() == argv, apple && apple[0] && !strncmp(apple[0], "executable_path=", 16),
			!strcmp(__progname, "libc_ours"), !strcmp(*_NSGetProgname(), "libc_ours"), ok_path, _NSGetExecutablePath(path, &small), small, __stack_chk_guard != 0);
		fprintf(stderr, "guard %lx\n", __stack_chk_guard);
		return 0;
	}
	if (!strcmp(mode, "smash")) return smash(argc > 2 ? atoi(argv[2]) : 200); /* the stack protector must stop this */
	if (!strcmp(mode, "fine")) return smash(16) == 'A' ? 0 : 1;
	void (*volatile opaque_free)(void *) = free; /* the compiler may not drop a pair it knows is undefined */
	if (!strcmp(mode, "double-free")) { void *p = malloc(40); opaque_free(p); opaque_free(p); return 0; }
	if (!strcmp(mode, "wild-free")) { char local[64]; opaque_free(local + 16); return 0; }
	if (!strcmp(mode, "abort")) { printf("before abort\n"); abort(); }
	if (!strcmp(mode, "exit-flush")) { printf("flushed by exit"); exit(0); }
	if (!strcmp(mode, "_exit-no-flush")) { printf("lost by _exit"); _exit(0); }
	if (!strcmp(mode, "size")) {
		int ok = 1;
		for (size_t n = 1; n < 300000; n = n * 2 + 1) { void *p = malloc(n); ok &= p && malloc_size(p) >= n; free(p); }
		printf("malloc_size covers every request: %d\n", ok);
		return !ok;
	}
	if (!strcmp(mode, "big-unmapped")) { /* a freed big block is returned to the system: touching it faults */
		volatile char *p = malloc(1 << 20); p[0] = 1; free((void *)p); return p[0];
	}
	fprintf(stderr, "libc_ours: unknown mode %s\n", mode);
	return 64;
}
