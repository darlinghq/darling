/* SPDX-License-Identifier: GPL-3.0-only */
/* Thread-local variables: initialised, zero filled, arrays, a rebased pointer, a dylib's variables, a dlopen'ed dylib's variables.
 * Usage: tlv_main LIBDIR [regs|dtor|dtor-exit]. ours and the host run the same file; "regs" is ours only (the host's thunk promises less). */
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define P(...) (printf(__VA_ARGS__), fflush(stdout))
#define YN(x) ((x) ? "yes" : "NO")
static int g_plain = 1234;
__thread int t_init = 42;
__thread int t_zero;
__thread char t_buf[100] = "hello";
__thread long t_big[300];
__thread int *t_gp = &g_plain;
extern __thread int l_init, l_zero;
extern __thread short l_arr[40];
extern int l_get(void), l_last(void), *l_addr(void);
extern void l_set(int);
extern int regs_check(void);
extern void _tlv_atexit(void (*)(void *), void *);
static void say(const char *s) { write(1, s, strlen(s)); }
static void d1(void *p) { say("tlv dtor 1\n"); }
static void d2(void *p) { say("tlv dtor 2\n"); }
static void h1(void) { say("atexit 1\n"); }
static void h2(void) { say("atexit 2\n"); }
static int disjoint(void *a, size_t na, void *b, size_t nb) { return (char *)a + na <= (char *)b || (char *)b + nb <= (char *)a; }
int main(int argc, char **argv)
{
	for (size_t n = 16; n <= 4096; n += 16) { volatile char *volatile x = malloc(n); for (size_t i = 0; i < n; i++) x[i] = (char)0xAA; free((void *)x); } /* so a block that must be zeroed is not fresh memory */
	if (argc > 2 && !strncmp(argv[2], "dtor", 4)) { /* _tlv_atexit destructors run newest first, before the atexit handlers, on return and on exit */
		atexit(h1); _tlv_atexit(d1, &t_init); atexit(h2); _tlv_atexit(d2, &t_zero);
		P("dtors registered\n");
		if (!strcmp(argv[2], "dtor-exit")) exit(3);
		return 4;
	}
	if (argc > 2) { int n = regs_check(); P("registers changed by the thunk: %d\n", n); return n != 0; }
	P("exe: init %d zero %d buf %s big0 %ld big299 %ld gp %d\n", t_init, t_zero, t_buf, t_big[0], t_big[299], *t_gp);
	t_init = 43; t_zero = -1; t_buf[1] = 'E'; t_big[299] = 77;
	int *a0 = &t_init; char *b0 = t_buf;
	P("exe after writes: %d %d %s %ld\n", t_init, t_zero, t_buf, t_big[299]);
	P("addresses stable: %s\n", YN(a0 == &t_init && b0 == t_buf));
	P("variables disjoint: %s\n", YN(disjoint(&t_init, 4, &t_zero, 4) && disjoint(t_buf, 100, t_big, sizeof t_big) && disjoint(&t_init, 4, t_buf, 100) && disjoint(&t_zero, 4, t_big, sizeof t_big)));
	P("aligned: %s\n", YN(((uintptr_t)t_big & 7) == 0 && ((uintptr_t)&t_init & 3) == 0));
	P("lib: init %d zero %d arr %d %d %d get %d\n", l_init, l_zero, l_arr[0], l_arr[1], l_arr[2], l_get());
	l_set(5);
	P("lib after l_set: zero %d last %d %d, exe sees the same variable: %s\n", l_zero, l_arr[39], l_last(), YN(&l_init == l_addr()));
	char path[512];
	snprintf(path, sizeof path, "%s/libTD.dylib", argv[1]);
	void *h = dlopen(path, RTLD_NOW);
	P("dlopen: %s\n", h ? "ok" : "NULL");
	if (!h) { P("%s\n", dlerror()); return 1; }
	int (*dget)(void) = (int (*)(void))dlsym(h, "d_get");
	void (*dset)(int) = (void (*)(int))dlsym(h, "d_set");
	int *(*daddr)(void) = (int *(*)(void))dlsym(h, "d_addr");
	char (*dpad)(void) = (char (*)(void))dlsym(h, "d_pad_last");
	P("dyn: get %d\n", dget());
	int *p = daddr();
	dset(500);
	P("dyn after set: get %d pad %c, address stable %s, exe variables intact %s\n", dget(), dpad(), YN(p == daddr()), YN(t_init == 43 && l_zero == 5));
	P("dlclose: %d, still usable: %d\n", dlclose(h), dget());
	return 0;
}
