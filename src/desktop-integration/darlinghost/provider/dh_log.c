// SPDX-License-Identifier: GPL-3.0-only
// The log writer, see dh_log.h. One mutex protects the queue and the buckets; it is held only to copy a line in or out, never across a write.
#include "dh_log.h"
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define DH_LOG_BURST 100 // guest lines: --test-log-burst N replaces it, for tests that count the lines
#define DH_LOG_PER_SEC 1
#define DH_LOG_POLICY_BURST 10
#define DH_LOG_REPORT_SEC 1 // the counts of dropped lines are reported at most this often

static pthread_mutex_t lg_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t lg_more = PTHREAD_COND_INITIALIZER, lg_done = PTHREAD_COND_INITIALIZER;
static char lg_q[DH_LOG_QUEUE][DH_LOG_LINE]; static unsigned short lg_len[DH_LOG_QUEUE]; static unsigned long lg_before[DH_LOG_QUEUE]; // lg_before: lines lost just before this one
static unsigned lg_head, lg_n; static int lg_busy, lg_started, lg_err; // lg_busy: the writer holds a line it has not finished writing
static unsigned long lg_lost, lg_guest_dropped, lg_policy_dropped; // lg_lost: lost since the last line that was queued
static struct timespec lg_reported; // when the counts were last put in the queue
typedef struct { double tokens, burst; struct timespec last; } bucket;
static bucket lg_guest = { DH_LOG_BURST, DH_LOG_BURST, { 0, 0 } }, lg_policy = { DH_LOG_POLICY_BURST, DH_LOG_POLICY_BURST, { 0, 0 } };
static int lg_fd = 2; // the tests point it elsewhere (with __atomic_store_n: the writer reads it without the lock)

// 0, or -1 if the line (or its rest) is lost: a dead reader or any other error. A guest can set O_NONBLOCK on the shared description: then poll waits
// instead of write (the wait is the writer's own; dh_log_flush gives up after its time whatever this does).
static int put_line(const char *s, size_t n)
{
	while (n) {
		int fd = __atomic_load_n(&lg_fd, __ATOMIC_RELAXED); ssize_t w = write(fd, s, n);
		if (w > 0) { s += w; n -= (size_t)w; continue; }
		if (w < 0 && errno == EINTR) continue;
		if (w == 0 || errno != EAGAIN) return -1;
		struct pollfd p = { .fd = fd, .events = POLLOUT }; poll(&p, 1, 1000); usleep(1000); // the sleep bounds the loop whatever poll says
	}
	return 0;
}

static int enqueue(const char *l, size_t n) // under lg_mu: 0, or -1 if the queue is full; the lines lost before it are recorded with it
{
	if (lg_n >= DH_LOG_QUEUE) return -1;
	unsigned i = (lg_head + lg_n++) % DH_LOG_QUEUE; memcpy(lg_q[i], l, n); lg_len[i] = (unsigned short)n; lg_before[i] = lg_lost; lg_lost = 0;
	return 0;
}

static int pending(void) { return lg_guest_dropped || lg_policy_dropped || lg_lost; } // under lg_mu

// under lg_mu: the counts of dropped lines become lines of the queue, so they stand where the lines were dropped and the flush writes them too
static void report(void)
{
	char b[DH_LOG_LINE]; int n;
	clock_gettime(CLOCK_MONOTONIC, &lg_reported);
	if (lg_guest_dropped && (n = snprintf(b, sizeof b, "dh-provider: %lu messages of guests not logged\n", lg_guest_dropped)) > 0 && !enqueue(b, (size_t)n)) lg_guest_dropped = 0;
	if (lg_policy_dropped && (n = snprintf(b, sizeof b, "dh-provider: %lu policy disconnects not logged\n", lg_policy_dropped)) > 0 && !enqueue(b, (size_t)n)) lg_policy_dropped = 0;
}

static void *writer(void *a)
{
	(void)a;
	for (;;) {
		char line[DH_LOG_LINE]; size_t len; unsigned long before;
		pthread_mutex_lock(&lg_mu);
		for (;;) {
			struct timespec now; clock_gettime(CLOCK_MONOTONIC, &now);
			double since = (double)(now.tv_sec - lg_reported.tv_sec) + (double)(now.tv_nsec - lg_reported.tv_nsec) / 1e9;
			if ((lg_guest_dropped || lg_policy_dropped) && since >= DH_LOG_REPORT_SEC) report();
			if (lg_n || (lg_lost && !lg_err)) break; // after a write error a count alone is not tried again, only with the next line
			if ((lg_guest_dropped || lg_policy_dropped) && !lg_err) { struct timespec rel = { 0, 100000000L }; pthread_cond_timedwait_relative_np(&lg_more, &lg_mu, &rel); } // counts waiting: look again soon
			else pthread_cond_wait(&lg_more, &lg_mu); // nothing to do: no wake-up until a line comes
		}
		len = 0; before = lg_lost;
		if (lg_n) { len = lg_len[lg_head]; before = lg_before[lg_head]; memcpy(line, lg_q[lg_head], len); lg_head = (lg_head + 1) % DH_LOG_QUEUE; lg_n--; }
		else lg_lost = 0; // only a count, nothing behind it
		lg_busy = 1;
		pthread_mutex_unlock(&lg_mu);
		unsigned long gone = 0; int err = 0;
		if (before) { char s[96]; int k = snprintf(s, sizeof s, "dh-provider: %lu log lines lost, the log is not read fast enough\n", before); if (k > 0 && put_line(s, (size_t)k)) { gone += before; err = 1; } }
		if (len && put_line(line, len)) { gone++; err = 1; }
		pthread_mutex_lock(&lg_mu);
		lg_busy = 0; lg_err = err; lg_lost += gone; // a line that could not be written counts as lost
		if (!lg_n) pthread_cond_broadcast(&lg_done);
		pthread_mutex_unlock(&lg_mu);
	}
	return NULL;
}

static void start_writer(void) // under lg_mu
{
	pthread_t t; pthread_attr_t a;
	if (lg_started) return;
	lg_started = 1; pthread_attr_init(&a); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
	if (pthread_create(&t, &a, writer, NULL)) lg_started = 0; // not started: lines are counted as lost until a later call can start it
	pthread_attr_destroy(&a);
}

static void vlog(const char *fmt, va_list ap)
{
	char l[DH_LOG_LINE]; int n = vsnprintf(l, sizeof l, fmt, ap);
	if (n < 0) return;
	int cut = (size_t)n >= sizeof l - 1; if (cut) n = (int)sizeof l - 1 - 6; // room for "[cut]\n"
	if (!cut && n && l[n - 1] == '\n') n--; // the newline at the end is ours to put, any other control character is a guest's and becomes '?'
	for (int i = 0; i < n; i++) if ((unsigned char)l[i] < 0x20 || l[i] == 0x7f) l[i] = '?';
	if (cut) { memcpy(l + n, "[cut]", 5); n += 5; }
	l[n++] = '\n';
	pthread_mutex_lock(&lg_mu);
	start_writer();
	if (!lg_started || enqueue(l, (size_t)n)) lg_lost++;
	pthread_cond_signal(&lg_more);
	pthread_mutex_unlock(&lg_mu);
}

void dh_log(const char *fmt, ...) { va_list ap; va_start(ap, fmt); vlog(fmt, ap); va_end(ap); }

static int take(bucket *b, unsigned long *dropped) // the token bucket; a refused line is counted for the writer to report
{
	struct timespec now; int ok; clock_gettime(CLOCK_UPTIME_RAW, &now);
	pthread_mutex_lock(&lg_mu);
	if (b->last.tv_sec || b->last.tv_nsec) { b->tokens += ((double)(now.tv_sec - b->last.tv_sec) + (double)(now.tv_nsec - b->last.tv_nsec) / 1e9) * DH_LOG_PER_SEC; if (b->tokens > b->burst) b->tokens = b->burst; }
	b->last = now;
	if ((ok = b->tokens >= 1)) b->tokens -= 1; else { if (!pending()) clock_gettime(CLOCK_MONOTONIC, &lg_reported); (*dropped)++; start_writer(); pthread_cond_signal(&lg_more); } // the writer reports the count when its second is over
	pthread_mutex_unlock(&lg_mu);
	return ok;
}
void dh_log_guest(const char *fmt, ...) { if (!take(&lg_guest, &lg_guest_dropped)) return; va_list ap; va_start(ap, fmt); vlog(fmt, ap); va_end(ap); }
void dh_log_policy(const char *fmt, ...) { if (!take(&lg_policy, &lg_policy_dropped)) return; va_list ap; va_start(ap, fmt); vlog(fmt, ap); va_end(ap); }

int dh_log_flush(unsigned ms)
{
	struct timespec until; int ok;
	clock_gettime(CLOCK_REALTIME, &until); until.tv_sec += ms / 1000; until.tv_nsec += (long)(ms % 1000) * 1000000L; if (until.tv_nsec >= 1000000000L) { until.tv_sec++; until.tv_nsec -= 1000000000L; }
	pthread_mutex_lock(&lg_mu);
	report(); // the counts of dropped lines are written too
	pthread_cond_signal(&lg_more);
	while ((lg_n || lg_busy || (pending() && !lg_err)) && lg_started) {
		if (pthread_cond_timedwait(&lg_done, &lg_mu, &until)) break;
		if (!lg_n && (lg_guest_dropped || lg_policy_dropped)) { report(); pthread_cond_signal(&lg_more); } // the queue was full before
	}
	ok = !(lg_n || lg_busy || pending());
	pthread_mutex_unlock(&lg_mu);
	return ok;
}

void dh_log_set_burst(double lines) { pthread_mutex_lock(&lg_mu); lg_guest.tokens = lg_guest.burst = lines; lg_policy.tokens = lg_policy.burst = lines; pthread_mutex_unlock(&lg_mu); }
