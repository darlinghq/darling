// SPDX-License-Identifier: GPL-3.0-only
// The log writer of the provider (provider/dh_log.c, included here so that the test can point it at a pipe and read its counters). One line per case:
// "ok NAME" or "FAIL NAME: got G, want W".
#include "../provider/dh_log.c"
#include <errno.h>
#include <fcntl.h>
#include <stdatomic.h>
#include <stdlib.h>

static int ncases, fails;
static void expect(const char *name, long long got, long long want) { ncases++; if (got == want) printf("ok %s\n", name); else { printf("FAIL %s: got %lld, want %lld\n", name, got, want); fails++; } }
#include <sys/resource.h>
static double cpu(void) { struct rusage u; getrusage(RUSAGE_SELF, &u); return (double)u.ru_utime.tv_sec + (double)u.ru_stime.tv_sec + (double)(u.ru_utime.tv_usec + u.ru_stime.tv_usec) / 1e6; }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }

static int rd, wr; // the pipe the writer is pointed at
static char got[1 << 20]; static size_t gotn; static pthread_mutex_t gmu = PTHREAD_MUTEX_INITIALIZER;
static atomic_int reading;
static void *reader(void *a) { (void)a; char b[4096]; for (;;) { if (!atomic_load(&reading)) { usleep(2000); continue; } ssize_t n = read(rd, b, sizeof b); if (n <= 0) { usleep(1000); continue; } pthread_mutex_lock(&gmu); if (gotn + (size_t)n < sizeof got) { memcpy(got + gotn, b, (size_t)n); gotn += (size_t)n; } pthread_mutex_unlock(&gmu); } return NULL; }
static int count(const char *needle) { int c = 0; pthread_mutex_lock(&gmu); got[gotn] = 0; for (char *p = got; (p = strstr(p, needle)); p++) c++; pthread_mutex_unlock(&gmu); return c; }
static void clear(void) { pthread_mutex_lock(&gmu); gotn = 0; pthread_mutex_unlock(&gmu); }
static void fill_pipe(void) { int fl = fcntl(wr, F_GETFL); fcntl(wr, F_SETFL, fl | O_NONBLOCK); char z[4096]; memset(z, 'x', sizeof z); while (write(wr, z, sizeof z) > 0) { } fcntl(wr, F_SETFL, fl); }
static void wait_quiet(void) { for (int i = 0; i < 400; i++) { if (dh_log_flush(10)) break; } usleep(50000); }
static unsigned waiting(void) { pthread_mutex_lock(&lg_mu); unsigned n = lg_n; pthread_mutex_unlock(&lg_mu); return n; }

static void *start_reading_later(void *a) { (void)a; usleep(300000); atomic_store(&reading, 1); return NULL; }
static pthread_mutex_t locks[8];
static void *logger(void *p) { long i = (long)p; for (int k = 0; k < 100; k++) { pthread_mutex_lock(&locks[i]); dh_log("thread %ld line %d\n", i, k); pthread_mutex_unlock(&locks[i]); } return NULL; }

int main(void)
{
	int fd[2]; pthread_t rt; signal(SIGPIPE, SIG_IGN);
	if (pipe(fd)) return 2;
	rd = fd[0]; wr = fd[1]; __atomic_store_n(&lg_fd, wr, __ATOMIC_RELAXED); fcntl(rd, F_SETFL, fcntl(rd, F_GETFL) | O_NONBLOCK);
	pthread_create(&rt, NULL, reader, NULL); atomic_store(&reading, 1);

	dh_log("first %d\n", 1); dh_log("second"); dh_log("third\n"); wait_quiet();
	expect("lines arrive in order, each with one newline", count("first 1\nsecond\nthird\n"), 1);
	char big[700]; memset(big, 'y', 399); big[399] = 0; clear(); dh_log("%s", big); wait_quiet();
	pthread_mutex_lock(&gmu); size_t n = gotn; int nl = n && got[n - 1] == '\n'; pthread_mutex_unlock(&gmu);
	expect("a line of 400 bytes is written whole", n == 400 && nl, 1);
	memset(big, 'y', sizeof big - 1); big[sizeof big - 1] = 0; clear(); dh_log("%s", big); wait_quiet();
	pthread_mutex_lock(&gmu); n = gotn; nl = n >= 6 && !memcmp(got + n - 6, "[cut]\n", 6); pthread_mutex_unlock(&gmu);
	expect("a line longer than the buffer is cut, marked and ends with a newline", n < DH_LOG_LINE && nl, 1);
	clear(); dh_log("a\nb\tc\x1b[31m\rd %s\n", "x\ny"); wait_quiet();
	expect("control characters of a line become '?', so that no guest can forge a line", count("a?b?c?[31m?d x?y\n"), 1);

	// a pipe that nobody reads: no caller waits, at most 256 lines wait, the rest is counted and reported
	atomic_store(&reading, 0); usleep(20000); clear(); fill_pipe();
	double t0 = now(); for (int i = 0; i < 1000; i++) dh_log("flood %d\n", i); double dt = now() - t0;
	expect("1000 lines into a full pipe return at once", dt < 0.5, 1);
	expect("at most 256 lines wait", waiting() <= DH_LOG_QUEUE, 1);
	t0 = now(); int flushed = dh_log_flush(500); dt = now() - t0;
	expect("the flush gives up", flushed, 0); expect("the flush waits about its time and not longer", dt > 0.4 && dt < 0.9, 1);
	atomic_store(&reading, 1); wait_quiet(); usleep(1200000); wait_quiet();
	// every gap in the numbers of the lines that came out has a "N log lines lost" between its two neighbours, with N the size of the gap, and a
	// loss at the end stands at the end: the count is where the lines were lost, not before older lines that were still waiting
	int written = 0, lostn = 0, prev = -1, pend = 0, wrong = 0, markers = 0;
	pthread_mutex_lock(&gmu); got[gotn] = 0;
	for (char *ln = got, *e; *ln; ln = e + 1) {
		e = strchr(ln, '\n'); if (!e) break; *e = 0; int idx;
		char *fp = strstr(ln, "flood "); // the first one may follow the filler of the pipe on its line
		if (fp && sscanf(fp, "flood %d", &idx) == 1) { written++; if (idx - prev - 1 != pend) wrong++; prev = idx; pend = 0; }
		else if (strstr(ln, " log lines lost")) { int v = 0; if (sscanf(strchr(ln, ':') + 1, "%d", &v) == 1) { lostn += v; pend += v; markers++; } }
		else if (strstr(ln, "ggg")) { }
	}
	if (999 - prev != pend) wrong++;
	pthread_mutex_unlock(&gmu);
	expect("what was dropped is reported", lostn > 0, 1); expect("lines written and lines lost are the 1000", written + lostn, 1000);
	expect("the count of lost lines stands where the lines were lost, each gap has its count", wrong + (markers == 0), 0);
	expect("the flush works once the reader reads", dh_log_flush(500), 1);

	// the bucket for guest lines: a burst, then drops, and the count comes out although no further line does
	clear(); dh_log_set_burst(5); for (int i = 0; i < 50; i++) dh_log_guest("guest line %d\n", i);
	usleep(2500000); wait_quiet();
	expect("guest lines: the burst passes", count("guest line "), 5);
	expect("guest lines: the dropped count is printed although the flood stopped", count("45 messages of guests not logged"), 1);
	clear(); dh_log_set_burst(3); pthread_mutex_lock(&lg_mu); clock_gettime(CLOCK_MONOTONIC, &lg_reported); pthread_mutex_unlock(&lg_mu); // a report was just made: only the flush writes the count at once, not the writer's own timer
	for (int i = 0; i < 10; i++) dh_log_guest("second flood %d\n", i);
	usleep(100000); // the three lines are written, the queue is empty, and the count of 7 waits: only the flush writes it now
	dh_log_flush(500); usleep(100000);
	expect("the flush before the end writes the count of dropped guest lines at once", count("7 messages of guests not logged"), 1);
	// the queue is full when the flush wants to add the count of dropped guest lines: it adds it as soon as there is room, within its time
	atomic_store(&reading, 0); usleep(20000); clear(); fill_pipe(); dh_log_set_burst(3);
	for (int i = 0; i < 300; i++) dh_log("filler %d\n", i);
	for (int i = 0; i < 8; i++) dh_log_guest("full queue guest %d\n", i);
	pthread_t rt2; pthread_create(&rt2, NULL, start_reading_later, NULL);
	int fok = dh_log_flush(3000); pthread_join(rt2, NULL); usleep(100000);
	expect("the flush with a full queue still writes the count of dropped guest lines", fok == 1 && count("5 messages of guests not logged") == 1, 1);
	// a policy line has a bucket of its own
	clear(); pthread_mutex_lock(&lg_mu); lg_policy.tokens = lg_policy.burst = DH_LOG_POLICY_BURST; pthread_mutex_unlock(&lg_mu); for (int i = 0; i < 12; i++) dh_log_policy("policy line %d\n", i);
	usleep(2500000); wait_quiet();
	expect("policy lines: their own burst passes while the guest bucket is empty", count("policy line "), 10);
	expect("policy lines: the dropped ones are counted", count("2 policy disconnects not logged"), 1);

	// a guest sets O_NONBLOCK on the shared description: the full pipe then answers EAGAIN, and the writer must wait, not drop
	atomic_store(&reading, 0); usleep(20000); clear(); fill_pipe(); int fl0 = fcntl(wr, F_GETFL); fcntl(wr, F_SETFL, fl0 | O_NONBLOCK);
	for (int i = 0; i < 200; i++) dh_log("nonblock %d\n", i);
	usleep(300000); atomic_store(&reading, 1); wait_quiet(); wait_quiet(); usleep(200000);
	expect("O_NONBLOCK on the shared stderr: all 200 lines come out once the pipe is read", count("nonblock "), 200);
	fcntl(wr, F_SETFL, fl0);
	// a dead reader (EPIPE) and a closed descriptor (EBADF) lose the lines, the writer goes on and does not spin on the count it cannot write
	for (int k = 0; k < 2; k++) {
		int p2[2]; if (pipe(p2)) return 2; close(p2[0]); if (k) close(p2[1]); // k 0: the write end of a pipe without reader, k 1: a descriptor that is closed
		clear(); __atomic_store_n(&lg_fd, p2[1], __ATOMIC_RELAXED); double c0 = cpu();
		for (int i = 0; i < 3; i++) dh_log("to a dead log %d\n", i);
		usleep(1500000); double used = cpu() - c0;
		__atomic_store_n(&lg_fd, wr, __ATOMIC_RELAXED); dh_log("back again %d\n", k); wait_quiet();
		expect(k ? "EBADF: the writer does not spin (CPU of 1.5 s under 0.3 s)" : "EPIPE: the writer does not spin (CPU of 1.5 s under 0.3 s)", used < 0.3, 1);
		expect(k ? "EBADF: the writer goes on once the log works again" : "EPIPE: the writer goes on once the log works again", count(k ? "back again 1\n" : "back again 0\n"), 1);
		if (!k) close(p2[1]);
	}

	// eight threads log while each holds a lock that the main thread wants, with a pipe nobody reads
	atomic_store(&reading, 0); usleep(20000); clear(); fill_pipe();
	pthread_t th[8]; for (int i = 0; i < 8; i++) pthread_mutex_init(&locks[i], NULL);
	t0 = now(); for (long i = 0; i < 8; i++) pthread_create(&th[i], NULL, logger, (void *)i);
	double worst = 0;
	for (int r = 0; r < 200; r++) for (int i = 0; i < 8; i++) { double a = now(); pthread_mutex_lock(&locks[i]); double b = now() - a; pthread_mutex_unlock(&locks[i]); if (b > worst) worst = b; }
	for (int i = 0; i < 8; i++) pthread_join(th[i], NULL);
	dt = now() - t0;
	expect("8 threads log under their own locks into a full pipe: nobody waits for the writer", dt < 1.0 && worst < 0.2, 1);
	atomic_store(&reading, 1);
	printf("CASES %d fails=%d\n", ncases, fails);
	return fails ? 1 : 0;
}
