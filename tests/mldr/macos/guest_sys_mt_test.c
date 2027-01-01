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
 * table row can look at the busy marks.
 * guest_sys_mt_test mmap: no mmap leaves a descriptor behind, and one thread maps a number shared while another puts the
 * stdin file and an ordinary one on it in turn.
 * guest_sys_mt_test held, likewise for ftruncate, futimes, FIONBIO, getdirentries and openat
 * with a dirfd, and two calls on one number. */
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
#include <time.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

#define THREADS 8
#define ROUNDS 300
#define TARGET 100 /* THREADS/2 targets from here */

/* Only the mmap row maps, and into nothing: gmem_map counts the shared maps that got the file behind stdin. A shared map
 * first gives the swapping thread a moment to finish another dup2, the worst time for a number that is not held. */
static int g_mapping;
static long g_map_error;
static ino_t g_stdin_ino;
static unsigned long g_hits;
static _Atomic unsigned long g_swaps;
static _Atomic int g_swapping;
/* Bounded: a call that holds the number keeps the swapper waiting. */
static void swap_gap(void)
{
	if (!atomic_load(&g_swapping)) return;
	const unsigned long seen = atomic_load(&g_swaps);
	const uint64_t end = clock_gettime_nsec_np(CLOCK_UPTIME_RAW) + 200000;
	while (atomic_load(&g_swaps) == seen && clock_gettime_nsec_np(CLOCK_UPTIME_RAW) < end) sched_yield();
}
/* the file the host call is about to act on, after the swapping thread had its moment */
static void seen(int fd)
{
	struct stat st;
	if (!atomic_load(&g_swapping)) return;
	swap_gap();
	if (!fstat(fd, &st) && st.st_ino == g_stdin_ino) g_hits++;
}
long gmem_map(uint64_t addr, uint64_t len, unsigned prot, unsigned flags, long fd, long off)
{
	(void)len, (void)prot, (void)off;
	if (!g_mapping) abort();
	if (g_map_error) return g_map_error;
	if (flags & GMEM_MAP_SHARED) seen((int)fd);
	return (long)addr;
}
long gmem_unmap(uint64_t addr, uint64_t len) { (void)addr, (void)len; if (!g_mapping) abort(); return 0; }
long gmem_check(uint64_t addr, uint64_t len, unsigned access) { (void)addr, (void)len, (void)access; abort(); }
long gmem_pin(uint64_t addr, uint64_t len, unsigned access) { (void)addr, (void)len, (void)access; abort(); }
void gmem_unpin(uint64_t addr, uint64_t len) { (void)addr, (void)len; abort(); }

#ifdef GUEST_SYS_SRC
/* For the row with two holders: a host call stays inside until it is let go, in the order it came. */
static _Atomic int g_parking, g_inside, g_go;
static void park(void)
{
	if (!atomic_load(&g_parking)) return;
	const int me = atomic_fetch_add(&g_inside, 1) + 1;
	while (atomic_load(&g_go) < me) usleep(10000); /* asleep whenever settle looks */
}

/* For the row with a late holder: this thread, once woken, stays off the fd lock until it is let go. */
static _Thread_local int t_late;
static _Atomic int g_let;
static int t_cond_wait(pthread_cond_t *cond, pthread_mutex_t *lock)
{
	const int r = pthread_cond_wait(cond, lock);
	if (t_late) {
		pthread_mutex_unlock(lock);
		while (!atomic_load(&g_let)) usleep(1000);
		pthread_mutex_lock(lock);
	}
	return r;
}

/* For the FIOCLEX row: what another thread does right after this one next releases the fd lock. */
static _Thread_local void (*t_gap)(void);
static int t_unlock(pthread_mutex_t *lock)
{
	const int r = pthread_mutex_unlock(lock);
	void (*const gap)(void) = t_gap;
	t_gap = NULL;
	if (gap) gap();
	return r;
}

extern ssize_t __getdirentries64(int fd, void *buf, size_t nbytes, off_t *basep);
static int t_openat(int dirfd, const char *path, int flags, mode_t mode)
{
	struct stat st;
	if (atomic_load(&g_swapping)) swap_gap();
	const int r = openat(dirfd, path, flags, mode);
	if (atomic_load(&g_swapping) && r >= 0 && !fstat(r, &st) && st.st_ino == g_stdin_ino) g_hits++;
	return r;
}
static int t_ftruncate(int fd, off_t len) { park(); seen(fd); return ftruncate(fd, len); }
static int t_futimes(int fd, const struct timeval *tv) { seen(fd); return futimes(fd, tv); }
static int t_ioctl(int fd, unsigned long cmd, void *arg) { seen(fd); return ioctl(fd, cmd, arg); }
static ssize_t t_getdirentries(int fd, void *buf, size_t n, off_t *pos) { seen(fd); return __getdirentries64(fd, buf, n, pos); }
#define pthread_cond_wait t_cond_wait
#define pthread_mutex_unlock t_unlock
#define openat(dirfd, path, flags, mode) t_openat(dirfd, path, flags, mode)
#define ftruncate t_ftruncate
#define futimes t_futimes
#define ioctl(fd, cmd, arg) t_ioctl(fd, cmd, arg)
#define __getdirentries64 t_getdirentries
#include GUEST_SYS_SRC
#undef pthread_cond_wait
#undef pthread_mutex_unlock
#undef openat
#undef ftruncate
#undef futimes
#undef ioctl
#undef __getdirentries64
#else
#include "guest_sys.h"
#endif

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
	CHECK(guest_sys_fioclex(&gs, g_r, GS_FIOCLEX) == EBADF, "FIOCLEX on a number being closed or replaced");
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

#define TRIES 5000
#define AT 0x10000000ull

static int marks(void)
{
	int n = 0;
#ifdef GUEST_SYS_SRC
	fd_lock();
	for (unsigned i = 0; i < sizeof g_fd_busy; i++) n += g_fd_busy[i];
	fd_unlock();
#endif
	return n;
}

static int map(uint64_t fd, uint64_t flags, int64_t off)
{
	uint64_t at;
	return guest_sys_mmap(&gs, AT, GMEM_PAGE * 4, 3, flags, (int32_t)fd, off, &at);
}

static uint64_t g_alias, g_plain, g_swapped;

static void *swapper(void *arg)
{
	uint64_t out;
	(void)arg;
	while (atomic_load(&g_swapping)) {
		CHECK(!guest_sys_dup2(&gs, g_alias, g_swapped, &out), "swap");
		atomic_fetch_add(&g_swaps, 1);
		usleep(20);
		CHECK(!guest_sys_dup2(&gs, g_plain, g_swapped, &out), "swap");
		atomic_fetch_add(&g_swaps, 1);
		usleep(20); /* both files stay long enough to be found */
	}
	return 0;
}

static int temp_file(char *path, size_t cap, int flags)
{
	const char *dir = getenv("TMPDIR");
	snprintf(path, cap, "%s/gsmt-map.XXXXXX", dir ? dir : "/tmp");
	const int made = mkstemp(path);
	CHECK(made >= 0 && !ftruncate(made, GMEM_HOST_PAGE), "temporary file");
	close(made);
	const int fd = open(path, flags);
	CHECK(fd >= 0, "temporary file");
	return fd;
}

static char g_in_path[1024], g_path[1024];

/* fd 0 on a file of its own, a dup of it, and an ordinary file */
static void setup(void)
{
	struct stat st;
	signal(SIGALRM, on_alarm);
	alarm(60);
	const int in = temp_file(g_in_path, sizeof g_in_path, O_RDWR);
	CHECK(!fstat(in, &st) && dup2(in, 0) == 0, "stdin");
	g_stdin_ino = st.st_ino;
	close(in);
	CHECK(!guest_sys_dup(&gs, 0, &g_alias), "dup stdin");
	close(temp_file(g_path, sizeof g_path, O_RDWR));
	CHECK(!guest_sys_open(&gs, g_path, O_RDWR, 0, &g_plain), "open");
}

static int maps(void)
{
	uint64_t wo, nul, out, c;
	setup();
	g_mapping = 1;
	gs.use_gmem = true, gs.allow_shared_fixed = true, gs.win_size = 1ull << 32;
	CHECK(!guest_sys_win_init(&gs, AT, AT + 64 * GMEM_HOST_PAGE), "window");
	CHECK(!guest_sys_open(&gs, g_path, O_WRONLY, 0, &wo), "open");
	CHECK(!guest_sys_open(&gs, "/dev/null", O_RDWR, 0, &nul) && !guest_sys_dup(&gs, g_plain, &g_swapped), "open");

	/* every way out of an mmap of a descriptor */
	const uint64_t priv = GS_MAP_PRIVATE, shared = GS_MAP_SHARED, fixed = GS_MAP_PRIVATE | GS_MAP_FIXED;
	const struct { uint64_t fd, flags; int64_t off; long gmem; int want; } way[] = {
		{g_plain, priv, 0, 0, 0}, {g_plain, fixed, 0, 0, 0}, {g_plain, priv, 1, 0, EINVAL}, {nul, priv, 0, 0, ENODEV},
		{wo, priv, 0, 0, EACCES}, {g_alias, shared, 0, 0, EACCES}, {g_plain, priv, 0, -ENOMEM, ENOMEM},
		{g_plain, fixed, 0, -ENOMEM, ENOMEM}, {63, priv, 0, 0, EBADF},
	};
	const unsigned before = open_fds();
	for (unsigned i = 0; i < sizeof way / sizeof *way; i++) {
		g_map_error = way[i].gmem;
		CHECK(map(way[i].fd, way[i].flags, way[i].off) == way[i].want, "an mmap ended differently");
		CHECK(open_fds() == before && !marks(), "an mmap left a descriptor or a mark behind");
	}
	g_map_error = 0;
	CHECK(guest_sys_mmap(&gs, AT + 1, GMEM_PAGE, 3, fixed, (int32_t)g_plain, 0, &out) == EINVAL, "unaligned");
	CHECK(guest_sys_mmap(&gs, gs.win_size, GMEM_PAGE, 3, fixed, (int32_t)g_plain, 0, &out) == ENOMEM, "outside");
	CHECK(guest_sys_mmap(&gs, 0, 128 * GMEM_HOST_PAGE, 3, priv, (int32_t)g_plain, 0, &out) == ENOMEM, "window full");
	CHECK(open_fds() == before && !marks(), "an mmap left a descriptor or a mark behind");
	struct rlimit normal;
	CHECK(!getrlimit(RLIMIT_NOFILE, &normal), "getrlimit");
	limit(64);
	while (!guest_sys_open(&gs, "/dev/null", O_RDONLY, 0, &c)) {}
	const unsigned full = open_fds();
	CHECK(!map(g_plain, priv, 0) && map(g_plain, priv, 1) == EINVAL, "mmap with no descriptor free");
	CHECK(open_fds() == full && !marks(), "an mmap left a descriptor or a mark behind");
	for (uint64_t fd = nul + 2; fd < 64; fd++) (void)guest_sys_close(&gs, fd);
	limit(normal.rlim_cur);

	pthread_t t;
	unsigned long mapped = 0, refused = 0, other = 0;
	atomic_store(&g_swapping, 1);
	CHECK(!pthread_create(&t, 0, swapper, 0), "thread");
	for (int i = 0; i < TRIES; i++) {
		alarm(60);
		const int err = map(g_swapped, GS_MAP_SHARED | GS_MAP_FIXED, 0);
		if (!err) mapped++;
		else if (err == EACCES) refused++;
		else other++;
		usleep(20); /* the swapper gets its turn */
	}
	atomic_store(&g_swapping, 0);
	pthread_join(t, 0);
	unlink(g_in_path);
	unlink(g_path);
	printf("mmap against dup2: tries=%d hits=%lu mapped=%lu refused=%lu other=%lu\n", TRIES, g_hits, mapped, refused, other);
	CHECK(!g_hits, "the stdin file was mapped shared");
	CHECK(!other, "an mmap during a dup2 failed");
	CHECK(mapped && refused, "the swap did not show both files");
	printf("ok guest_sys_mt mmap\n");
	return 0;
}

#ifdef GUEST_SYS_SRC
static int call_ftruncate(uint64_t fd) { return guest_sys_ftruncate(&gs, fd, GMEM_HOST_PAGE); }
static int call_futimes(uint64_t fd) { return guest_sys_futimes(&gs, fd, NULL); }
static int call_fionbio(uint64_t fd) { return guest_sys_fionbio(&gs, fd, 0); }
static int call_getdirentries(uint64_t fd)
{
	char buf[4096];
	int64_t pos = -1;
	return guest_sys_getdirentries(&gs, fd, buf, sizeof buf, &pos) < 0 ? errno : pos == -1 ? EIO : 0; /* the position is set */
}

static void race(const char *name, int (*call)(uint64_t), uint64_t plain)
{
	unsigned long done = 0, refused = 0, other = 0;
	pthread_t t;
	CHECK(!guest_sys_dup(&gs, plain, &g_swapped), "dup");
	g_plain = plain;
	g_hits = 0;
	atomic_store(&g_swapping, 1);
	CHECK(!pthread_create(&t, 0, swapper, 0), "thread");
	for (int i = 0; i < TRIES; i++) {
		alarm(60);
		const int err = call(g_swapped);
		if (!err) done++;
		else if (err == EBADF) refused++;
		else other++;
		usleep(20); /* the swapper gets its turn */
	}
	atomic_store(&g_swapping, 0);
	pthread_join(t, 0);
	CHECK(!guest_sys_close(&gs, g_swapped), "close");
	printf("%s against dup2: tries=%d hits=%lu done=%lu refused=%lu other=%lu\n", name, TRIES, g_hits, done, refused, other);
	if (g_hits) printf("FAIL: %s reached the stdin file\n", name), exit(1);
	CHECK(done && refused && !other, "the swap did not show both files, or a call failed otherwise");
}

static uint64_t g_dir;
static int call_openat(uint64_t fd)
{
	uint64_t opened;
	const int err = guest_sys_openat(&gs, fd, "fd/0", O_RDONLY, 0, &opened);
	if (!err) CHECK(!guest_sys_close(&gs, opened), "close");
	return err;
}

/* A directory of our own with a file fd/0, and /dev, where the same name is stdin. */
static void openat_rows(void)
{
	char dir[1024], sub[1100], file[1100];
	const char *tmp = getenv("TMPDIR");
	uint64_t dev, c, opened, again;
	snprintf(dir, sizeof dir, "%s/gsmt-dir.XXXXXX", tmp ? tmp : "/tmp");
	CHECK(mkdtemp(dir), "temporary directory");
	snprintf(sub, sizeof sub, "%s/fd", dir);
	snprintf(file, sizeof file, "%s/0", sub);
	CHECK(!mkdir(sub, 0700), "temporary directory");
	const int made = open(file, O_CREAT | O_WRONLY, 0600);
	CHECK(made >= 0 && !close(made), "temporary file");
	CHECK(!guest_sys_open(&gs, dir, O_RDONLY, 0, &g_dir) && !guest_sys_open(&gs, "/dev", O_RDONLY, 0, &dev), "open");
	const unsigned before = open_fds();
	const struct { uint64_t fd; const char *path; int want; } way[] = {
		{g_dir, "fd/0", 0}, {g_dir, "fd/none", ENOENT}, {dev, "fd/0", EACCES}, {g_alias, "fd/0", ENOTDIR},
		{63, "fd/0", EBADF}, {0, "fd/0", EBADF}, {63, "/dev/null", 0},
	};
	for (unsigned i = 0; i < sizeof way / sizeof *way; i++) {
		const int err = guest_sys_openat(&gs, way[i].fd, way[i].path, O_RDONLY, 0, &opened);
		CHECK(err == way[i].want, "an openat ended differently");
		if (!err) CHECK(!guest_sys_close(&gs, opened), "close");
		CHECK(open_fds() == before && !marks(), "openat left a descriptor or a mark behind");
	}
	/* a limit below the table, where the copy takes a number the guest could get */
	struct rlimit normal;
	CHECK(!getrlimit(RLIMIT_NOFILE, &normal), "getrlimit");
	limit(64);
	CHECK(!guest_sys_open(&gs, "/dev/null", O_RDONLY, 0, &c) && !guest_sys_close(&gs, c), "open");
	CHECK(!guest_sys_openat(&gs, g_dir, "fd/0", O_RDONLY, 0, &opened) && opened == c, "openat did not get the lowest free number");
	CHECK(!guest_sys_close(&gs, opened), "close");
	while (!guest_sys_open(&gs, "/dev/null", O_RDONLY, 0, &again)) c = again;
	CHECK(guest_sys_openat(&gs, g_dir, "fd/0", O_RDONLY, 0, &opened) == EMFILE, "openat with no descriptor free");
	CHECK(!guest_sys_close(&gs, c), "close");
	CHECK(guest_sys_openat(&gs, g_dir, "fd/0", O_RDONLY, 0, &opened) == EMFILE, "openat with one descriptor free");
	for (uint64_t fd = dev + 1; fd < 64; fd++) (void)guest_sys_close(&gs, fd);
	limit(normal.rlim_cur);
	const uint64_t alias = g_alias;
	g_alias = dev; /* what the swapper puts on the number in turn with the directory */
	g_plain = g_dir;
	CHECK(!guest_sys_dup(&gs, g_dir, &g_swapped), "dup");
	unsigned long done = 0, refused = 0, other = 0;
	pthread_t t;
	g_hits = 0;
	atomic_store(&g_swapping, 1);
	CHECK(!pthread_create(&t, 0, swapper, 0), "thread");
	for (int i = 0; i < TRIES; i++) {
		alarm(60);
		const int err = call_openat(g_swapped);
		if (!err) done++;
		else if (err == EACCES) refused++;
		else other++;
		usleep(20); /* the swapper gets its turn */
	}
	atomic_store(&g_swapping, 0);
	pthread_join(t, 0);
	g_alias = alias;
	unlink(file);
	rmdir(sub);
	rmdir(dir);
	printf("openat against dup2: tries=%d hits=%lu done=%lu refused=%lu other=%lu\n", TRIES, g_hits, done, refused, other);
	CHECK(!g_hits, "openat reached the stdin file");
	CHECK(done && refused && !other, "the swap did not show both directories, or an openat failed otherwise");
}

static uint64_t g_twice;
static int g_twice_err[3];
static _Atomic int g_closed;
static void *holder(void *arg)
{
	g_twice_err[(uintptr_t)arg] = guest_sys_ftruncate(&gs, g_twice, GMEM_HOST_PAGE);
	return 0;
}
static void *closer(void *arg)
{
	(void)arg;
	g_twice_err[2] = guest_sys_close(&gs, g_twice);
	g_closed = 1;
	return 0;
}

/* A second call on a held number waits for the first; a close then waits for the second, whose mark the first did not take. */
static void two_holders(void)
{
	pthread_t a, b, c;
	CHECK(!guest_sys_dup(&gs, g_plain, &g_twice), "dup");
	atomic_store(&g_parking, 1);
	CHECK(!pthread_create(&a, 0, holder, 0), "thread");
	while (atomic_load(&g_inside) < 1) usleep(100);
	CHECK(!pthread_create(&b, 0, holder, (void *)1), "thread");
	settle(b, 0);
	const int early = atomic_load(&g_inside) > 1;
	atomic_store(&g_go, 1);
	while (atomic_load(&g_inside) < 2) usleep(100);
	CHECK(!pthread_create(&c, 0, closer, 0), "thread");
	settle(c, &g_closed);
	const int closed = g_closed;
	atomic_store(&g_go, 100);
	pthread_join(a, 0);
	pthread_join(b, 0);
	pthread_join(c, 0);
	atomic_store(&g_parking, 0);
	CHECK(!early, "a second holder did not wait");
	CHECK(!closed, "a close did not wait for the second holder");
	CHECK(!g_twice_err[0] && !g_twice_err[1] && !g_twice_err[2] && !marks(), "two holders and a close");
}

static void *late_holder(void *arg)
{
	t_late = 1;
	return holder(arg);
}

/* A holder that waits while its number is closed must not use it: the host may have the number by then. */
static void late_after_close(void)
{
	pthread_t a, b, c;
	CHECK(!guest_sys_dup(&gs, g_plain, &g_twice), "dup");
	atomic_store(&g_inside, 0);
	atomic_store(&g_go, 0);
	atomic_store(&g_parking, 1);
	CHECK(!pthread_create(&a, 0, holder, 0), "thread");
	while (atomic_load(&g_inside) < 1) usleep(100);
	CHECK(!pthread_create(&b, 0, late_holder, (void *)1), "thread");
	settle(b, 0);
	g_closed = 0;
	CHECK(!pthread_create(&c, 0, closer, 0), "thread");
	settle(c, &g_closed);
	atomic_store(&g_go, 100);
	pthread_join(a, 0);
	pthread_join(c, 0);
	const int host = open(g_path, O_RDWR);
	CHECK(host == (int)g_twice, "the host did not get the closed number");
	atomic_store(&g_let, 1);
	pthread_join(b, 0);
	atomic_store(&g_parking, 0);
	CHECK(!close(host), "close");
	CHECK(!g_twice_err[0] && !g_twice_err[2], "a holder and a close");
	CHECK(g_twice_err[1] == EBADF, "a holder that waited out a close used the number");
	CHECK(!marks(), "a held call left its mark");
}

static uint64_t g_pair[2];
static int g_pair_err[4];
static _Atomic int g_pair_done[4];
static void *pair_holder(void *arg)
{
	const uintptr_t i = (uintptr_t)arg;
	g_pair_err[i] = guest_sys_ftruncate(&gs, g_pair[i], GMEM_HOST_PAGE);
	return 0;
}
static void *pair_closer(void *arg)
{
	const uintptr_t i = (uintptr_t)arg;
	g_pair_err[2 + i] = guest_sys_close(&gs, g_pair[i]);
	g_pair_done[2 + i] = 1;
	return 0;
}

/* Two numbers held, a close waiting for each: whichever one is released, its close goes on. The closes queue in both
 * orders, so that a wake-up of one waiter alone picks the wrong one in one of them. */
static void two_numbers(void)
{
	for (int first = 0; first < 2; first++) {
		pthread_t h[2], c[2];
		atomic_store(&g_inside, 0);
		atomic_store(&g_go, 0);
		atomic_store(&g_parking, 1);
		for (uintptr_t i = 0; i < 2; i++) {
			CHECK(!guest_sys_dup(&gs, g_plain, &g_pair[i]), "dup");
			CHECK(!pthread_create(&h[i], 0, pair_holder, (void *)i), "thread");
			while (atomic_load(&g_inside) < (int)i + 1) usleep(100);
		}
		for (int k = 0; k < 2; k++) {
			const uintptr_t i = (uintptr_t)(first ^ k);
			g_pair_done[2 + i] = 0;
			CHECK(!pthread_create(&c[i], 0, pair_closer, (void *)i), "thread");
			settle(c[i], &g_pair_done[2 + i]);
		}
		CHECK(!g_pair_done[2] && !g_pair_done[3], "a close did not wait for a holder");
		for (int i = 0; i < 2; i++) {
			atomic_store(&g_go, i + 1);
			pthread_join(h[i], 0);
			settle(c[i], &g_pair_done[2 + i]);
			CHECK(g_pair_done[2 + i], "a waiter slept through the release of its number");
			pthread_join(c[i], 0);
		}
		atomic_store(&g_parking, 0);
		CHECK(!g_pair_err[0] && !g_pair_err[1] && !g_pair_err[2] && !g_pair_err[3] && !marks(), "two numbers held and closed");
	}
}

static uint64_t g_cloexec;
static int g_host, g_host_flags;
static void close_and_reopen(void)
{
	CHECK(!guest_sys_close(&gs, g_cloexec), "close");
	g_host = open(g_path, O_RDWR | g_host_flags);
}

/* A close and a host open of the number cannot come between the look-up and the call. */
static void cloexec_rows(void)
{
	for (int clear = 0; clear < 2; clear++) {
		const uint32_t cmd = clear ? GS_FIONCLEX : GS_FIOCLEX;
		CHECK(!guest_sys_dup(&gs, g_plain, &g_cloexec), "dup");
		CHECK(!fcntl((int)g_cloexec, F_SETFD, clear ? FD_CLOEXEC : 0), "F_SETFD");
		CHECK(!guest_sys_fioclex(&gs, g_cloexec, cmd) && fcntl((int)g_cloexec, F_GETFD) == (clear ? 0 : FD_CLOEXEC), "FIOCLEX on a guest descriptor");
		g_host_flags = clear ? O_CLOEXEC : 0;
		t_gap = close_and_reopen;
		CHECK(!guest_sys_fioclex(&gs, g_cloexec, cmd), "FIOCLEX failed");
		CHECK(!t_gap && g_host == (int)g_cloexec, "the host did not get the closed number");
		CHECK(fcntl(g_host, F_GETFD) == (clear ? FD_CLOEXEC : 0), "a FIOCLEX changed a descriptor of the host");
		CHECK(guest_sys_fioclex(&gs, g_cloexec, cmd) == EBADF, "FIOCLEX on a number of the host");
		CHECK(!close(g_host), "close");
		for (uint64_t fd = 0; fd < 3; fd++) CHECK(guest_sys_fioclex(&gs, fd, cmd) == EBADF, "FIOCLEX on stdio");
		CHECK(!marks(), "FIOCLEX left a mark");
	}
}

static int held(void)
{
	uint64_t dir, c;
	setup();
	CHECK(!guest_sys_open(&gs, ".", O_RDONLY, 0, &dir), "open");
	const struct { const char *name; int (*call)(uint64_t); uint64_t plain; } calls[] = {
		{"ftruncate", call_ftruncate, g_plain}, {"futimes", call_futimes, g_plain}, {"fionbio", call_fionbio, g_plain},
		{"getdirentries", call_getdirentries, dir},
	};
	/* every way out */
	const unsigned before = open_fds();
	for (unsigned i = 0; i < sizeof calls / sizeof *calls; i++) {
		CHECK(!calls[i].call(calls[i].plain), "a held call failed");
		CHECK(!marks(), "a held call left its mark");
		CHECK(calls[i].call(g_alias) == EBADF && calls[i].call(0) == EBADF && calls[i].call(63) == EBADF, "a held call on stdio or a free number");
		CHECK(!marks() && open_fds() == before, "a held call left its mark");
	}
	CHECK(guest_sys_ftruncate(&gs, g_plain, -1) == EINVAL && call_getdirentries(g_plain) && !marks(), "a failed host call left its mark");
	struct rlimit normal;
	CHECK(!getrlimit(RLIMIT_NOFILE, &normal), "getrlimit");
	limit(64);
	while (!guest_sys_open(&gs, "/dev/null", O_RDONLY, 0, &c)) {}
	for (unsigned i = 0; i < sizeof calls / sizeof *calls; i++) CHECK(!calls[i].call(calls[i].plain), "a held call with no descriptor free");
	for (uint64_t fd = dir + 1; fd < 64; fd++) (void)guest_sys_close(&gs, fd);
	limit(normal.rlim_cur);
	for (unsigned i = 0; i < sizeof calls / sizeof *calls; i++) race(calls[i].name, calls[i].call, calls[i].plain);
	g_plain = calls[0].plain;
	two_holders();
	two_numbers(); /* before the next row, which needs every waiter woken */
	late_after_close();
	cloexec_rows();
	openat_rows();
	unlink(g_in_path);
	unlink(g_path);
	printf("ok guest_sys_mt held\n");
	return 0;
}
#endif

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
	if (argc == 2 && !strcmp(argv[1], "mmap")) return maps();
#ifdef GUEST_SYS_SRC
	if (argc == 2 && !strcmp(argv[1], "held")) return held();
#endif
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
