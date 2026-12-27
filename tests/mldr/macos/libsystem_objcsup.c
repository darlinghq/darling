/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest and host probe of libsystem_objcsup.sh. Built twice from this file: -DHOST against the live macOS libSystem, and as a
 * freestanding guest against the private libSystem. `pub.` lines must match byte for byte; `priv.` lines are the guest's own
 * checks and must all be ok. Guest mode "abort_reason" ends in abort_with_reason by design. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifdef HOST
#include <execinfo.h>
#else
extern int backtrace(void **, int);
extern char **backtrace_symbols(void *const *, int);
extern void backtrace_symbols_fd(void *const *, int, int);
extern void abort_with_reason(unsigned, unsigned long long, const char *, unsigned long long);
extern void _simple_asl_log(int, const char *, const char *);
extern int os_feature_enabled_simple(const char *, const char *, int);
extern int os_variant_has_internal_diagnostics(const char *);
extern int pipe(int[2]);
extern long read(int, void *, unsigned long);
extern void _exit(int);
#endif

static void *pcs[16];
static int depth;
__attribute__((noinline)) void *bt_probe(void) { depth = backtrace(pcs, 16); return pcs[0]; }
__attribute__((noinline)) void *bt_f1(void) { void *r = bt_probe(); __asm__ volatile("" ::: "memory"); return r; }
__attribute__((noinline)) void *bt_f2(void) { void *r = bt_f1(); __asm__ volatile("" ::: "memory"); return r; }
__attribute__((noinline)) void *bt_f3(void) { void *r = bt_f2(); __asm__ volatile("" ::: "memory"); return r; }
static int in(void *pc, void *fn) { return (char *)pc > (char *)fn && (char *)pc - (char *)fn < 128; }

static void pub_cases(void)
{
	bt_f3();
	/* the first entry returns into the caller of backtrace, then one entry per frame up the chain */
	printf("pub.bt_chain=%s\n", depth >= 4 && in(pcs[0], bt_probe) && in(pcs[1], bt_f1) && in(pcs[2], bt_f2) && in(pcs[3], bt_f3) ? "ok" : "bad");
	int fds[2];
	pipe(fds);
	backtrace_symbols_fd(pcs, 4, fds[1]);
	close(fds[1]);
	char buf[4096];
	long got = read(fds[0], buf, sizeof buf - 1);
	int lines = 0;
	for (long i = 0; i < got; i++) lines += buf[i] == '\n';
	printf("pub.bt_fd_lines=%d\n", lines);
	char **syms = backtrace_symbols(pcs, 4);
	int same = syms != 0;
	long off = 0;
	for (int i = 0; syms && i < 4; i++) {
		size_t n = strlen(syms[i]);
		same = same && off + (long)n + 1 <= got && !memcmp(buf + off, syms[i], n) && buf[off + n] == '\n';
		off += (long)n + 1;
	}
	printf("pub.bt_symbols_match_fd=%s\n", same && off == got ? "ok" : "bad");
	free(syms);
	printf("pub.bt_zero_size=%d\n", backtrace(pcs, 0));
}

#ifndef HOST
static void res(const char *name, int ok) { printf("priv.%s=%s\n", name, ok ? "ok" : "bad"); }

static void support_cases(void)
{
	void *pc = (char *)&write + 4;
	char **s = backtrace_symbols(&pc, 1);
	res("bt_symbol_names_libsystem", s && strstr(s[0], "write") && s[0][0] == '0');
	free(s);
	void *junk = (void *)16;
	s = backtrace_symbols(&junk, 1);
	res("bt_symbol_unknown_pc", s && strstr(s[0], "???") && strstr(s[0], "0x0000000000000010"));
	free(s);
	_simple_asl_log(5, "objcsup", "asl line for stderr");
	res("feature_false", os_feature_enabled_simple("a", "b", 1) == 0 && os_variant_has_internal_diagnostics("x") == 0);
}
#endif

int main(int argc, char **argv)
{
#ifndef HOST
	if (argc > 1 && !strcmp(argv[1], "abort_reason")) { abort_with_reason(5, 0x1234, "boom", 0); printf("survived\n"); fflush(stdout); _exit(0); }
#else
	(void)argc; (void)argv;
#endif
	pub_cases();
#ifndef HOST
	support_cases();
#endif
	fflush(stdout);
#ifndef HOST
	_exit(0);
#endif
	return 0;
}
