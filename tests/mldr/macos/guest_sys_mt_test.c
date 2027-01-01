/* SPDX-License-Identifier: GPL-3.0-only */
/* The fd table of guest_sys.c under threads, built with ThreadSanitizer (guest_sys_mt.sh). Without an argument: open, dup,
 * dup2, fcntl, pipe and close at once, the threads meeting on the same dup2 targets; afterwards the table lists what the
 * kernel has open. guest_sys_mt_test dup2|close|own_fd|host_fd: one writer of the table against a reader of it. After each
 * change the writer waits, through relaxed atomics, which order nothing, until the reader has looked; a lock missing from
 * that function is then a race in every run.
 * guest_sys_mt_test dup|fcntl|pipe|shares_stdio: likewise for the writers that copy a stdio descriptor or make a pipe, and
 * for the reader of the stdio mark.
 * guest_sys_mt_test hang fifo|pty close|dup2|stdin, built without ThreadSanitizer: a close or dup2 of a descriptor with a
 * read in progress, which macOS makes wait for the read, and what other threads must still be able to do meanwhile.
 * guest_sys_mt_test table, built the same way: what dup2 onto an open descriptor leaves behind, when it works, when it
 * fails and when no descriptor is free, and what it marks busy then.
 * The build without ThreadSanitizer names guest_sys.c or a mutant of it in GUEST_SYS_SRC and includes it, so that the
 * table row can look at the busy marks. */
#ifdef GUEST_SYS_SRC
#include GUEST_SYS_SRC
#else
#include "guest_sys.h"
#endif
#include "gmem.h"

#include <errno.h>
#include <fcntl.h>
#include <mach/mach.h>
#include <pthread.h>
#include <signal.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

#define THREADS 8
#define ROUNDS 300
#define TARGET 100 /* THREADS/2 targets from here */

/* the fd calls map nothing */
long gmem_map(uint64_t addr, uint64_t len, unsigned prot, unsigned flags, long fd, long off) { (void)addr, (void)len, (void)prot, (void)flags, (void)fd, (void)off; abort(); }
long gmem_unmap(uint64_t addr, uint64_t len) { (void)addr, (void)len; abort(); }
long gmem_check(uint64_t addr, uint64_t len, unsigned access) { (void)addr, (void)len, (void)access; abort(); }
long gmem_pin(uint64_t addr, uint64_t len, unsigned access) { (void)addr, (void)len, (void)access; abort(); }
void gmem_unpin(uint64_t addr, uint64_t len) { (void)addr, (void)len; abort(); }

static void die(const char *fmt, ...) { printf("FAIL: die: %s\n", fmt); exit(1); }
static struct guest_sys gs = { .die_fn = die };
static _Atomic unsigned long g_calls;
static _Atomic int g_writing;
static _Atomic unsigned long g_reads;
static const char *g_storm;
static uint64_t g_a, g_read = TARGET; /* the writer's descriptor, and the one it changes */

static int g_reads_stdio; /* set before the reader starts: it asks for the stdio mark, not for the descriptor */

static void *reader(void *arg)
{
	(void)arg;
	while (atomic_load_explicit(&g_writing, memory_order_relaxed)) {
		if (g_reads_stdio) (void)guest_sys_shares_stdio(&gs, g_read);
		else (void)guest_sys_host_fd(&gs, g_read, 0);
		atomic_fetch_add_explicit(&g_reads, 1, memory_order_relaxed);
		sched_yield();
	}
	return 0;
}

static void wait_for_read(void)
{
	const unsigned long from = atomic_load_explicit(&g_reads, memory_order_relaxed);
	while (atomic_load_explicit(&g_reads, memory_order_relaxed) < from + 2) sched_yield();
}

static int storm(void)
{
	pthread_t p;
	uint64_t b, out;
	if (guest_sys_open(&gs, "/dev/null", O_RDONLY, 0, &g_a)) die("open");
	g_reads_stdio = !strcmp(g_storm, "dup") || !strcmp(g_storm, "fcntl") || !strcmp(g_storm, "shares_stdio");
	/* every call below that makes a descriptor gets the lowest free one, this one */
	if (!strcmp(g_storm, "own_fd") || !strcmp(g_storm, "dup") || !strcmp(g_storm, "fcntl") || !strcmp(g_storm, "pipe")) {
		if (guest_sys_open(&gs, "/dev/null", O_RDONLY, 0, &g_read) || guest_sys_close(&gs, g_read)) die("open");
	}
	atomic_store(&g_writing, 1);
	if (pthread_create(&p, 0, reader, 0)) return 2;
	for (int i = 0; i < 20; i++) {
		wait_for_read();
		if (!strcmp(g_storm, "own_fd")) {
			if (guest_sys_open(&gs, "/dev/null", O_RDONLY, 0, &b)) die("open");
			wait_for_read();
			if (guest_sys_close(&gs, b)) die("close");
			continue;
		}
		if (!strcmp(g_storm, "dup") || !strcmp(g_storm, "fcntl")) {
			int hfd;
			if (strcmp(g_storm, "dup") ? guest_sys_fcntl_check(&gs, 0, F_DUPFD, 3, "pc", 0, &hfd, &b) : guest_sys_dup(&gs, 0, &b))
				die("dup");
			wait_for_read();
			if (guest_sys_close(&gs, b)) die("close");
			continue;
		}
		if (!strcmp(g_storm, "pipe")) {
			uint64_t r, w;
			if (guest_sys_pipe(&gs, &r, &w)) die("pipe");
			wait_for_read();
			if (guest_sys_close(&gs, r) || guest_sys_close(&gs, w)) die("close");
			continue;
		}
		if (guest_sys_dup2(&gs, !strcmp(g_storm, "shares_stdio") ? 0 : g_a, TARGET, &out)) die("dup2");
		if (!strcmp(g_storm, "close") && guest_sys_close(&gs, TARGET)) die("close");
	}
	wait_for_read();
	atomic_store_explicit(&g_writing, 0, memory_order_relaxed);
	pthread_join(p, 0);
	printf("ok guest_sys_mt %s\n", g_storm);
	return 0;
}

#define CHECK(c, what) do { if (!(c)) { printf("FAIL: %s\n", what); fflush(stdout); _exit(1); } } while (0)

static uint64_t g_r, g_w, g_src, g_null;
static const char *g_op;
static _Atomic int g_got, g_op_done, g_late_done;
static int g_op_err, g_late_err;

static void on_alarm(int sig)
{
	(void)sig;
	static const char m[] = "FAIL: hang: a call that must not wait did\n";
	(void)!write(1, m, sizeof m - 1);
	_exit(3);
}

/* returns once the thread waits in the kernel or has set done */
static void settle(pthread_t p, _Atomic int *done)
{
	for (int seen = 0; seen < 50 && !(done && atomic_load(done));) {
		thread_basic_info_data_t info;
		mach_msg_type_number_t n = THREAD_BASIC_INFO_COUNT;
		usleep(1000);
		/* a close that waits for a read is not interruptible */
		const int waiting = !thread_info(pthread_mach_thread_np(p), THREAD_BASIC_INFO, (thread_info_t)&info, &n) &&
		                    (info.run_state == TH_STATE_WAITING || info.run_state == TH_STATE_UNINTERRUPTIBLE);
		seen = waiting ? seen + 1 : 0;
	}
}

static void *blocked_reader(void *arg)
{
	char b[4];
	(void)arg;
	g_got = read((int)g_r, b, sizeof b) > 0;
	return 0;
}

static void *blocked_op(void *arg)
{
	uint64_t out;
	(void)arg;
	g_op_err = strcmp(g_op, "close") ? guest_sys_dup2(&gs, g_src, g_r, &out) : guest_sys_close(&gs, g_r);
	g_op_done = 1;
	return 0;
}

static void *late_dup2(void *arg)
{
	uint64_t out;
	(void)arg;
	g_late_err = guest_sys_dup2(&gs, g_null, g_r, &out);
	g_late_done = 1;
	return 0;
}

static void open_pair(const char *kind)
{
	if (!strcmp(kind, "pty")) {
		const int m = posix_openpt(O_RDWR | O_NOCTTY);
		CHECK(m >= 0 && !grantpt(m) && !unlockpt(m), "no pty");
		CHECK(!guest_sys_own_fd(&gs, m, &g_w), "own the master");
		CHECK(!guest_sys_open(&gs, ptsname(m), O_RDWR | O_NOCTTY, 0, &g_r), "open the slave");
	} else {
		char path[1024];
		const char *dir = getenv("TMPDIR");
		snprintf(path, sizeof path, "%s/gsmt-fifo.%d", dir ? dir : "/tmp", (int)getpid());
		CHECK(!mkfifo(path, 0600), "mkfifo");
		const int w = open(path, O_RDWR);
		CHECK(w >= 0 && !guest_sys_own_fd(&gs, w, &g_w), "open the fifo to write");
		CHECK(!guest_sys_open(&gs, path, O_RDONLY, 0, &g_r), "open the fifo to read");
		unlink(path);
	}
}

static int hang(const char *kind, const char *op)
{
	pthread_t reader_t, op_t, late_t;
	uint64_t a, b, out;
	int hfd;
	g_op = op;
	signal(SIGALRM, on_alarm);
	alarm(20);
	open_pair(kind);
	CHECK(!guest_sys_open(&gs, "/dev/null", O_RDONLY, 0, &g_null), "open");
	CHECK(!guest_sys_open(&gs, "/dev/null", O_RDONLY, 0, &g_src), "open");
	if (!strcmp(op, "stdin")) g_src = 0;
	CHECK(!pthread_create(&reader_t, 0, blocked_reader, 0), "thread");
	settle(reader_t, 0);
	CHECK(!pthread_create(&op_t, 0, blocked_op, 0), "thread");
	settle(op_t, &g_op_done);
	CHECK(!g_op_done, "the close or dup2 did not wait for the read: nothing was tested");
	/* everything here must return with the read still in progress */
	CHECK(guest_sys_host_fd(&gs, g_w, 0) == (int)g_w, "look-up");
	CHECK(!strcmp(op, "stdin") ? guest_sys_shares_stdio(&gs, g_r) : !guest_sys_shares_stdio(&gs, g_w),
	      "an alias of stdio in flight passes as ordinary");
	CHECK(!guest_sys_dup(&gs, g_w, &a) && !guest_sys_close(&gs, a), "dup");
	CHECK(!guest_sys_fcntl_check(&gs, g_w, F_DUPFD, 3, "pc", 0, &hfd, &a) && !guest_sys_close(&gs, a), "F_DUPFD");
	CHECK(!guest_sys_fcntl_check(&gs, g_w, F_GETFL, 0, "pc", 0, &hfd, &a), "F_GETFL");
	CHECK(!guest_sys_fcntl_check(&gs, g_w, F_SETFL, a, "pc", 0, &hfd, &b), "F_SETFL");
	CHECK(!guest_sys_fcntl_check(&gs, g_w, F_SETFD, FD_CLOEXEC, "pc", 0, &hfd, &a), "F_SETFD");
	CHECK(!guest_sys_pipe(&gs, &a, &b) && !guest_sys_close(&gs, a) && !guest_sys_close(&gs, b), "pipe");
	CHECK(!guest_sys_dup2(&gs, g_w, TARGET, &out) && !guest_sys_close(&gs, TARGET), "dup2 to another number");
	if (strcmp(op, "stdin")) CHECK(!guest_sys_close(&gs, g_src), "close of the source");
	CHECK(!pthread_create(&late_t, 0, late_dup2, 0), "thread");
	settle(late_t, &g_late_done);
	CHECK(guest_sys_host_fd(&gs, g_w, 0) == (int)g_w, "look-up"); /* the late dup2 holds nothing while it waits */
	CHECK(write((int)g_w, "x\n", 2) == 2, "write");
	pthread_join(reader_t, 0);
	pthread_join(op_t, 0);
	pthread_join(late_t, 0);
	CHECK(g_got, "the read got nothing");
	CHECK(!g_op_err, "the waiting close or dup2 failed");
	CHECK(!g_late_err, "the dup2 onto a number that was being closed failed");
	CHECK(gs.fds[g_r] && fcntl((int)g_r, F_GETFD) != -1 && !guest_sys_shares_stdio(&gs, g_r), "table after");
	printf("ok guest_sys_mt hang %s %s\n", kind, op);
	return 0;
}

/* descriptors the kernel has open, below and above the guest's table */
static unsigned open_fds(void)
{
	unsigned n = 0;
	for (int fd = 0; fd < 1024; fd++) n += fcntl(fd, F_GETFD) != -1;
	return n;
}

static void limit(rlim_t n)
{
	struct rlimit r;
	CHECK(!getrlimit(RLIMIT_NOFILE, &r), "getrlimit");
	r.rlim_cur = n;
	CHECK(!setrlimit(RLIMIT_NOFILE, &r), "setrlimit");
}

static int table(void)
{
	uint64_t a, b, c, out;
	signal(SIGALRM, on_alarm);
	alarm(20);
	limit(1024);
	open_pair("fifo");
	CHECK(!guest_sys_open(&gs, "/dev/null", O_RDONLY, 0, &a) && !guest_sys_open(&gs, "/dev/null", O_RDONLY, 0, &b), "open");
	unsigned before = open_fds();
	CHECK(!guest_sys_dup2(&gs, a, b, &out), "dup2 onto an open descriptor");
	CHECK(open_fds() == before, "a private copy was left open");
	/* a dup2 that fails: its target is above the limit by now */
	CHECK(!guest_sys_dup2(&gs, a, TARGET, &out), "dup2 to a free number");
	limit(TARGET / 2);
	before = open_fds();
	CHECK(guest_sys_dup2(&gs, a, TARGET, &out) == EBADF, "a dup2 above the limit did not fail");
	CHECK(open_fds() == before && gs.fds[TARGET] && !gs.stdio_dup[TARGET], "a failed dup2 left something behind");
	CHECK(!guest_sys_close(&gs, TARGET), "close after a failed dup2");
	/* the limit of a normal shell, and every number taken */
	limit(256);
	while (!guest_sys_open(&gs, "/dev/null", O_RDONLY, 0, &c)) {}
	CHECK(fcntl((int)a, F_DUPFD, 3) == -1 && errno == EMFILE, "the table is not full");
	before = open_fds();
	CHECK(!guest_sys_dup2(&gs, a, b, &out), "dup2 with a full table");
	CHECK(open_fds() == before, "a dup2 with a full table changed the number of descriptors");
	CHECK(!guest_sys_close(&gs, a) && !guest_sys_close(&gs, b), "close after a dup2 with a full table");
#ifdef GUEST_SYS_SRC
	pthread_t reader_t, op_t;
	/* a dup2 that waits with no number free: the marks are all that keeps its source open. Only looked at, never closed:
	 * without the mark that close can hang the process beyond SIGKILL. */
	CHECK(!guest_sys_open(&gs, "/dev/null", O_RDONLY, 0, &g_src), "open");
	while (!guest_sys_open(&gs, "/dev/null", O_RDONLY, 0, &c)) {}
	g_op = "dup2";
	CHECK(!pthread_create(&reader_t, 0, blocked_reader, 0), "thread");
	settle(reader_t, 0);
	CHECK(!pthread_create(&op_t, 0, blocked_op, 0), "thread");
	settle(op_t, &g_op_done);
	CHECK(!g_op_done, "the dup2 did not wait for the read: nothing was tested");
	fd_lock();
	const bool source = g_fd_busy[g_src], target = g_fd_busy[g_r];
	fd_unlock();
	CHECK(write((int)g_w, "x\n", 2) == 2, "write");
	pthread_join(reader_t, 0);
	pthread_join(op_t, 0);
	CHECK(source, "the source of a dup2 with a full table is not marked");
	CHECK(target, "the target of a waiting dup2 is not marked");
	CHECK(!g_op_err && !g_fd_busy[g_src] && !g_fd_busy[g_r], "the waiting dup2 with a full table");
#endif
	printf("ok guest_sys_mt table\n");
	return 0;
}

static void *worker(void *arg)
{
	const uint64_t to = TARGET + (uintptr_t)arg % (THREADS / 2);
	for (int i = 0; i < ROUNDS; i++) {
		uint64_t a, b, c, r, w, out;
		int hfd;
		if (guest_sys_open(&gs, "/dev/null", O_RDONLY, 0, &a)) continue;
		if (!guest_sys_dup(&gs, a, &b)) g_calls++, guest_sys_close(&gs, b);
		/* another thread may close the target at any time */
		if (!guest_sys_dup2(&gs, a, to, &out)) g_calls++;
		if (guest_sys_host_fd(&gs, to, 0) >= 0) g_calls++;
		if (guest_sys_shares_stdio(&gs, to)) printf("FAIL: a /dev/null descriptor shares stdio\n"), exit(1);
		if (!guest_sys_fcntl_check(&gs, a, F_DUPFD, 3, "pc", 0, &hfd, &c)) g_calls++, guest_sys_close(&gs, c);
		if (!guest_sys_pipe(&gs, &r, &w)) g_calls++, guest_sys_close(&gs, r), guest_sys_close(&gs, w);
		guest_sys_close(&gs, to);
		guest_sys_close(&gs, a);
	}
	return 0;
}

int main(int argc, char **argv)
{
	pthread_t p[THREADS];
	int open_before[sizeof gs.fds];
	alarm(120);
	if (argc == 4 && !strcmp(argv[1], "hang")) return hang(argv[2], argv[3]);
	if (argc == 2 && !strcmp(argv[1], "table")) return table();
	if (argc > 1) {
		g_storm = argv[1];
		return storm();
	}
	for (unsigned fd = 3; fd < sizeof gs.fds; fd++) open_before[fd] = fcntl((int)fd, F_GETFD) != -1;
	for (uintptr_t i = 0; i < THREADS; i++) if (pthread_create(&p[i], 0, worker, (void *)i)) return 2;
	for (int i = 0; i < THREADS; i++) pthread_join(p[i], 0);
	unsigned bad = 0;
	for (unsigned fd = 3; fd < sizeof gs.fds; fd++) {
		if (open_before[fd]) continue;
		if (gs.fds[fd] != (fcntl((int)fd, F_GETFD) != -1)) printf("FAIL: fd %u: table %d\n", fd, gs.fds[fd]), bad++;
	}
	if (bad || g_calls < THREADS * ROUNDS) {
		printf("FAIL: %u wrong entries, %lu calls succeeded\n", bad, (unsigned long)g_calls);
		return 1;
	}
	printf("ok guest_sys_mt calls=%lu\n", (unsigned long)g_calls);
	return 0;
}
