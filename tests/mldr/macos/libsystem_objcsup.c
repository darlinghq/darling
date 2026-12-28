/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest and host probe of libsystem_objcsup.sh. Built twice from this file: -DHOST against the live macOS libSystem, and as a
 * freestanding guest against the private libSystem. `pub.` lines must match byte for byte; `priv.` lines are the guest's own
 * checks and must all be ok. Guest mode "abort_reason" ends in abort_with_reason by design. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <strings.h>
#include <fcntl.h>
#include <errno.h>
#include <pthread.h>
#include <time.h>
typedef unsigned int u32;
typedef unsigned long long u64;
/* the calls under test by their own prototypes: no mach headers on either side */
extern u32 mach_task_self(void);
extern u32 mk_timer_create(void);
extern int mk_timer_destroy(u32), mk_timer_arm(u32, u64), mk_timer_cancel(u32, u64 *);
extern u64 mach_absolute_time(void);
struct tb { u32 numer, denom; };
extern int mach_timebase_info(struct tb *);
extern int mach_msg(void *, int, u32, u32, u32, u32, u32);
extern int mach_port_allocate(u32, u32, u32 *), mach_port_deallocate(u32, u32), mach_port_insert_right(u32, u32, u32, u32);
extern int mach_port_insert_member(u32, u32, u32), mach_port_extract_member(u32, u32, u32);
extern int task_threads(u32, u32 **, u32 *), thread_get_state(u32, int, u32 *, u32 *), vm_deallocate(u32, u64, u64);
extern u32 pthread_mach_thread_np(pthread_t);
#include "host/ha_probe.h"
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
#ifdef NOTOP
extern void libsystem_test_no_stack_top(int); /* in a LS_TEST_HOOKS build only: the sh builds this guest against its stub */
#endif
extern int vm_remap(u32, u64 *, u64, u64, int, u32, u64, int, int *, int *, int);
extern long read(int, void *, unsigned long);
extern void _exit(int);
#endif

__attribute__((unused)) static void res(const char *name, int ok) { printf("priv.%s=%s\n", name, ok ? "ok" : "bad"); }

static void *pcs[16];
static int depth;
__attribute__((noinline)) void *bt_probe(void) { depth = backtrace(pcs, 16); return pcs[0]; }
__attribute__((noinline)) void *bt_f1(void) { void *r = bt_probe(); __asm__ volatile("" ::: "memory"); return r; }
__attribute__((noinline)) void *bt_f2(void) { void *r = bt_f1(); __asm__ volatile("" ::: "memory"); return r; }
__attribute__((noinline)) void *bt_f3(void) { void *r = bt_f2(); __asm__ volatile("" ::: "memory"); return r; }
static int in(void *pc, void *fn) { return (char *)pc > (char *)fn && (char *)pc - (char *)fn < 128; }

/* backtrace over a frame chain the test plants: x29 (rbp) points at fr.lo, whose record leads to `next`. Both records live on this stack;
 * a next beyond the stack top must end the walk without being read. */
typedef unsigned long long u64_;
static int bt_with_fp(u64_ *fp, void **out, int size) { return ha_probe_backtrace_fp(fp, out, size); }

static void fake_frame_cases(const char *pfx)
{
	u64_ top = (u64_)pthread_get_stackaddr_np(pthread_self());
	struct { u64_ lo[2]; u64_ hi[2]; u64_ pad[2]; } fr __attribute__((aligned(16)));
	void *out[16];
	fr.lo[1] = 0x22; fr.hi[0] = 0; fr.hi[1] = 0x33; fr.pad[0] = 0x77; fr.pad[1] = 0;
	fr.lo[0] = (top + (1ull << 20)) & ~15ull;
	printf("%s.bt_fake_1mb_above_top=%d\n", pfx, bt_with_fp(fr.lo, out, 16));
	fr.lo[0] = (top + (12ull << 20)) & ~15ull;
	printf("%s.bt_fake_12mb_above_top=%d\n", pfx, bt_with_fp(fr.lo, out, 16));
	fr.lo[0] = (u64_)fr.hi + 1; /* ascending, in the stack, but odd: the host takes 4- and 8-aligned records, we take only 16 */
	printf("%s.bt_fake_misaligned=%d\n", pfx, bt_with_fp(fr.lo, out, 16));
	fr.hi[0] = (u64_)fr.lo; fr.lo[0] = (u64_)fr.hi; /* a cycle: the second record points back down */
	printf("%s.bt_fake_descending=%d\n", pfx, bt_with_fp(fr.hi, out, 16));
}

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
	/* the offset after the name is the distance from the symbol's start, whatever the address */
	{
		int offs_ok = 1;
		for (int k = 1; k <= 12; k += 11) {
			void *pc = (char *)&bt_f1 + k;
			char **o = backtrace_symbols(&pc, 1);
			const char *plus = o ? strrchr(o[0], '+') : 0;
			offs_ok = offs_ok && plus && atoi(plus + 1) == k;
			free(o);
		}
		printf("pub.bt_symbol_offset=%s\n", offs_ok ? "ok" : "bad");
	}
}

typedef struct { u32 bits, size, remote, local, voucher; int id; } hdr_t;
enum { RCV = 2, RCV_TIMEOUT = 0x100, SEND = 1, TIMED_OUT = 0x10004003 };
static u64 now_ns(void)
{
	struct tb t;
	mach_timebase_info(&t);
	return mach_absolute_time() * t.numer / t.denom;
}
static int recv_ms(u32 port, int ms)
{
	char buf[512];
	return mach_msg(buf, RCV | RCV_TIMEOUT, 0, sizeof buf, port, (u32)ms, 0);
}

static void timer_cases(void)
{
	struct tb t;
	mach_timebase_info(&t);
	u32 tm = mk_timer_create();
	u64 start = now_ns();
	mk_timer_arm(tm, mach_absolute_time() + 30000000ull * t.denom / t.numer);
	int early = recv_ms(tm, 5);
	int fired = recv_ms(tm, 500);
	u64 ms = (now_ns() - start) / 1000000;
	printf("pub.mk_timer_not_early=%s\n", early == TIMED_OUT ? "ok" : "bad");
	printf("pub.mk_timer_fires_on_time=%s\n", fired == 0 && ms >= 25 && ms < 200 ? "ok" : "bad");
	u64 left = 0;
	mk_timer_arm(tm, mach_absolute_time() + 5000000000ull * t.denom / t.numer);
	printf("pub.mk_timer_cancel=%d\n", mk_timer_cancel(tm, &left));
	/* the unexpired time comes back through the result pointer: about 5 s of it (as a duration or as the absolute fire time) */
	{
		u64 five = 5000000000ull * t.denom / t.numer, nowt = mach_absolute_time();
		int dur = left > five / 2 && left <= five + five / 10, abs_ = left > nowt && left - nowt > five / 2 && left - nowt <= five + five / 10; /* the kernel may round the fire time up */
		printf("pub.mk_timer_cancel_result=%s\n", dur || abs_ ? "ok" : "bad");
	}
	printf("pub.mk_timer_cancelled_silent=%s\n", recv_ms(tm, 20) == TIMED_OUT ? "ok" : "bad");
	printf("pub.mk_timer_destroy=%d\n", mk_timer_destroy(tm));
}

static void pset_cases(void)
{
	u32 self = mach_task_self(), port = 0, pset = 0;
	mach_port_allocate(self, 1, &port);
	mach_port_allocate(self, 3, &pset);
	mach_port_insert_right(self, port, port, 20);
	hdr_t m = { 20, sizeof(hdr_t), port, 0, 0, 77 };
	printf("pub.pset_insert=%d\n", mach_port_insert_member(self, port, pset));
	mach_msg(&m, SEND, sizeof m, 0, 0, 0, 0);
	char buf[512];
	int kr = mach_msg(buf, RCV | RCV_TIMEOUT, 0, sizeof buf, pset, 500, 0);
	printf("pub.pset_receives_member_message=%s\n", kr == 0 && ((hdr_t *)buf)->id == 77 ? "ok" : "bad");
	printf("pub.pset_extract=%d\n", mach_port_extract_member(self, port, pset));
	mach_msg(&m, SEND, sizeof m, 0, 0, 0, 0);
	printf("pub.pset_extracted_silent=%s\n", recv_ms(pset, 20) == TIMED_OUT ? "ok" : "bad");
	printf("pub.pset_extract_twice=%d\n", mach_port_extract_member(self, port, pset));
	mach_port_deallocate(self, port);
}

/* Section and segment lookups against the linker's own table: the sh passes `otool -l` of this very binary as S:seg:vmaddr:vmsize and
 * T:seg:sect:addr:size arguments. */
extern const char *getsectiondata(const void *, const char *, const char *, unsigned long *);
extern const char *getsegmentdata(const void *, const char *, unsigned long *);
extern const char *getsectdatafromheader_64(const void *, const char *, const char *, u64 *);
extern char _mh_execute_header;

static char fld[8][40];
static int split(const char *a)
{
	int n = 0, k = 0;
	for (; *a && n < 8; a++) {
		if (*a == ':') { fld[n++][k] = 0; k = 0; continue; }
		if (k < 39) fld[n][k++] = *a;
	}
	fld[n][k] = 0;
	return n + 1;
}

static void getsect_cases(int argc, char **argv)
{
	u64 text = 0;
	for (int i = 1; i < argc; i++)
		if (argv[i][0] == 'S' && split(argv[i]) == 4 && !strcmp(fld[1], "__TEXT")) text = strtoull(fld[2], 0, 0);
	int checked = 0, bad = 0;
	for (int i = 1; i < argc; i++) {
		int n = split(argv[i]);
		unsigned long size = 0;
		u64 usize = 0;
		if (argv[i][0] == 'S' && n == 4) {
			u64 vm = strtoull(fld[2], 0, 0), vsize = strtoull(fld[3], 0, 0);
			const char *p = getsegmentdata(&_mh_execute_header, fld[1], &size);
			int ok = p == (strcmp(fld[1], "__PAGEZERO") ? (const char *)&_mh_execute_header + (vm - text) : 0) && size == vsize;
			if (!ok) fprintf(stderr, "getsect mismatch: %s\n", argv[i]);
			bad += !ok;
		} else if (argv[i][0] == 'T' && n == 5) {
			u64 addr = strtoull(fld[3], 0, 0), sz = strtoull(fld[4], 0, 0);
			const char *p = getsectiondata(&_mh_execute_header, fld[1], fld[2], &size);
			const char *q = getsectdatafromheader_64(&_mh_execute_header, fld[1], fld[2], &usize);
			int ok = p == (const char *)&_mh_execute_header + (addr - text) && size == sz && (u64)q == addr && usize == sz;
			if (!ok) fprintf(stderr, "getsect mismatch: %s\n", argv[i]);
			bad += !ok;
		} else continue;
		checked++;
	}
	unsigned long none = 7;
	u64 unone = 7;
	printf("pub.getsect_all=%s\n", checked >= 6 && !bad ? "ok" : "bad");
	printf("pub.getsect_missing=%s\n", !getsectiondata(&_mh_execute_header, "__TEXT", "__nosuch", &none) && !getsectiondata(&_mh_execute_header, "__NOSUCH", "__text", &none)
		&& !getsegmentdata(&_mh_execute_header, "__NOSUCH", &none) && !getsectdatafromheader_64(&_mh_execute_header, "__text", "__TEXT", &unone) && none == 7 && unone == 0 ? "ok" : "bad");
}

/* the libc functions objc4 needs that the C library lacked: a scratch directory comes as the D:dir argument */
static void libc_cases(int argc, char **argv)
{
	static const int vals[] = { 0, 1, 2, 3, 0x80, 0x7fffffff, -1, -2147483647 - 1 };
	printf("pub.fls=");
	for (unsigned i = 0; i < sizeof vals / sizeof vals[0]; i++) printf("%d,", fls(vals[i]));
	printf("\n");
	int seen[3] = { 0, 0, 0 }, over = 0, hi = 0;
	for (int i = 0; i < 1000; i++) { unsigned r = arc4random_uniform(3); if (r < 3) seen[r]++; else over++; }
	/* 3 * 2^30 leaves 2^30 modulo-bias values: without the rejection a third of the results move to 1/2 below 2^30 */
	for (int i = 0; i < 600; i++) { unsigned r = arc4random_uniform(0xc0000000u); hi += r < 0x40000000u; over += r >= 0xc0000000u; }
	printf("pub.uniform=%s\n", !over && seen[0] > 200 && seen[1] > 200 && seen[2] > 200 && hi > 150 && hi < 250 ? "ok" : "bad");
	printf("pub.uniform_small=%u,%u\n", arc4random_uniform(0), arc4random_uniform(1));
	unsigned char a[300], b[300];
	memset(a, 0, sizeof a); memset(b, 0xa5, sizeof b);
	arc4random_buf(a, 280); arc4random_buf(b, 280);
	int tail_zero = 1, tail_diff = 0, canary = 1;
	for (int i = 256; i < 280; i++) { tail_zero = tail_zero && !a[i] && !b[i]; tail_diff += a[i] != b[i]; }
	for (int i = 280; i < 300; i++) canary = canary && !a[i] && b[i] == 0xa5;
	arc4random_buf(a, 0);
	{ /* every byte of every size is filled: over 16 calls a byte left alone would stay 0, and the byte after the buffer must stay untouched */
		static const int sizes[] = { 1, 255, 256, 257, 280 };
		int all = 1;
		for (unsigned si = 0; si < sizeof sizes / sizeof sizes[0]; si++) {
			int n = sizes[si];
			unsigned char ever[300];
			memset(ever, 0, sizeof ever);
			for (int r = 0; r < 16; r++) {
				memset(a, 0, sizeof a);
				arc4random_buf(a, (size_t)n);
				for (int i = 0; i < 300; i++) ever[i] |= a[i];
			}
			for (int i = 0; i < n; i++) all = all && ever[i];
			all = all && !ever[n];
		}
		printf("pub.arc4random_buf_every_byte=%s\n", all ? "ok" : "bad");
	}
	printf("pub.arc4random_buf=%s\n", !tail_zero && tail_diff && canary && memcmp(a, b, 256) ? "ok" : "bad");
	printf("pub.issetugid=%d\n", issetugid());
	const char *dir = 0;
	for (int i = 1; i < argc; i++) if (argv[i][0] == 'D' && argv[i][1] == ':') dir = argv[i] + 2;
	char path[512];
	snprintf(path, sizeof path, "%s/ftrunc.txt", dir ? dir : "/nonexistent");
	int fd = open(path, O_RDWR | O_CREAT, 0600);
	printf("pub.fsync=%d\n", fsync(fd));
	int r = ftruncate(fd, 5);
	long end = lseek(fd, 0, 2);
	r += ftruncate(fd, 0) ? 100 : 0;
	printf("pub.ftruncate=%d,%ld,%ld\n", r, end, (long)lseek(fd, 0, 2));
	close(fd);
	fd = open(path, O_RDONLY);
	errno = 0;
	int ro = ftruncate(fd, 1);
	printf("pub.ftruncate_readonly=%d,%d\n", ro, errno);
	close(fd);
	unlink(path);
	errno = 0; int f1 = fsync(-1); int e1 = errno;
	errno = 0; int f2 = ftruncate(-1, 0); int e2 = errno;
	printf("pub.bad_fd=%d,%d,%d,%d\n", f1, e1, f2, e2);
}

static int gate[2];
static void *park(void *arg) { char c; (void)arg; read(gate[0], &c, 1); return 0; }

static void thread_cases(void)
{
	pthread_t t[3];
	pipe(gate);
	for (int i = 0; i < 3; i++) pthread_create(&t[i], 0, park, 0);
	nanosleep(&(struct timespec){ 0, 100000000 }, 0); /* let them reach the read */
	u32 *list = 0, n = 0, self = mach_task_self();
	int kr = task_threads(self, &list, &n);
	printf("pub.task_threads_kr=%d\n", kr);
	printf("pub.task_threads_count=%s\n", n >= 4 ? "ge4" : "lt4");
#ifndef HOST
	res("task_threads_exact", n == 4);
#endif
	u32 st[300], cnt = sizeof st / sizeof st[0];
	int flavor = HA_PROBE_STATE_FLAVOR, want = HA_PROBE_STATE_WORDS, sp_word = HA_PROBE_STATE_SP_WORD, pc_word = HA_PROBE_STATE_PC_WORD;
	cnt = (u32)want;
	kr = thread_get_state(pthread_mach_thread_np(t[0]), flavor, st, &cnt);
	u64 sp = ((u64)st[sp_word + 1] << 32) | st[sp_word], pc = ((u64)st[pc_word + 1] << 32) | st[pc_word];
	printf("pub.thread_get_state=%s\n", kr == 0 && cnt == (u32)want && sp > 0x1000 && !(sp & 15) && pc > 0x1000 && HA_PROBE_PC_ALIGNED(pc) ? "ok" : "bad");
	int nflavor = HA_PROBE_WIDE_FLAVOR, nwant = HA_PROBE_WIDE_WORDS;
	cnt = (u32)nwant;
	for (u32 i = 0; i < 300; i++) st[i] = 0xdeadbeefu;
	kr = thread_get_state(pthread_mach_thread_np(t[0]), nflavor, st, &cnt);
	int stale = 0; /* words of the flavor the call did not write, and words past it it must not touch */
	for (int i = 0; i < nwant; i++) stale += st[i] == 0xdeadbeefu;
	for (int i = nwant; i < 300; i++) stale += st[i] != 0xdeadbeefu;
	printf("pub.thread_get_state_neon=%d,%u,%d\n", kr, cnt, stale);
	cnt = 2;
	printf("pub.thread_get_state_small_count=%d\n", thread_get_state(pthread_mach_thread_np(t[0]), flavor, st, &cnt));
	cnt = 4;
	printf("pub.thread_get_state_bad_flavor=%d\n", thread_get_state(pthread_mach_thread_np(t[0]), 999, st, &cnt));
	for (u32 i = 0; i < n; i++) mach_port_deallocate(self, list[i]);
	vm_deallocate(self, (u64)(unsigned long)list, n * sizeof(u32));
	write(gate[1], "xxx", 3);
	for (int i = 0; i < 3; i++) pthread_join(t[i], 0);
}

#ifndef HOST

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
	/* vm_remap is mach_vm_remap: a copy of a page lands at a new address with the same bytes (the block trampolines depend on it); bad arguments fail */
	{
		extern unsigned long vm_page_size;
		u64 len = vm_page_size, dst = 0;
		char *src = mmap(0, len, 3, 0x1002, -1, 0);
		int cur = 0, max = 0;
		strcpy(src, "remapped");
		int kr = vm_remap(mach_task_self(), &dst, len, 0, 1, mach_task_self(), (u64)(unsigned long)src, 1, &cur, &max, 1);
		src[0] = 'X'; /* a copy: the new page does not change */
		res("vm_remap_copies", kr == 0 && dst && dst != (u64)(unsigned long)src && !strcmp((char *)(unsigned long)dst, "remapped") && cur == 3);
		res("vm_remap_bad_args", vm_remap(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0) != 0);
	}
	res("feature_false", os_feature_enabled_simple("a", "b", 1) == 0 && os_variant_has_internal_diagnostics("x") == 0);
}
#endif

static void atexit_note(void) { printf("atexit ran\n"); fflush(stdout); }

int main(int argc, char **argv)
{
#ifndef HOST
#ifdef NOTOP
	if (argc > 1 && !strcmp(argv[1], "notop")) { /* a thread with no known stack top: one frame, never a guessed window */
		libsystem_test_no_stack_top(1);
		fake_frame_cases("notop");
		void *one[4];
		printf("notop.bt_plain=%d,%d\n", backtrace(one, 4), backtrace(one, 0));
		fflush(stdout);
		_exit(0);
	}
#endif
	if (argc > 1 && !strcmp(argv[1], "abort_long")) { char big[401]; memset(big, 'x', 400); big[400] = 0; abort_with_reason(5, 0x1234, big, 0); printf("survived\n"); fflush(stdout); _exit(0); }
	if (argc > 1 && !strcmp(argv[1], "abort_reason")) { abort_with_reason(5, 0x1234, "boom", 0); printf("survived\n"); fflush(stdout); _exit(0); }
	if (argc > 1 && !strcmp(argv[1], "exit7")) { atexit(atexit_note); _Exit(7); }
#else
	if (argc > 1 && !strcmp(argv[1], "exit7")) { atexit(atexit_note); _Exit(7); }
#endif
	pub_cases();
	fake_frame_cases("pub");
	timer_cases();
	pset_cases();
	thread_cases();
	getsect_cases(argc, argv);
	libc_cases(argc, argv);
#ifndef HOST
	support_cases();
#endif
	fflush(stdout);
#ifndef HOST
	_exit(0);
#endif
	return 0;
}
