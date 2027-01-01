// SPDX-License-Identifier: GPL-3.0-only
// The log writer, see dh_log.h. One mutex protects the queue and the two buckets; it is held only to copy a line in or out, never across a write.
#include "dh_log.h"
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define DH_LOG_BURST 100 // guest lines: --test-log-burst N replaces it, for tests that count the lines
#define DH_LOG_PER_SEC 1
#define DH_LOG_POLICY_BURST 10

static pthread_mutex_t lg_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t lg_more = PTHREAD_COND_INITIALIZER, lg_done = PTHREAD_COND_INITIALIZER;
static char lg_q[DH_LOG_QUEUE][DH_LOG_LINE]; static unsigned char lg_len[DH_LOG_QUEUE];
static unsigned lg_head, lg_n; static int lg_busy, lg_started; // lg_busy: the writer holds a line it has not finished writing
static unsigned long lg_lost, lg_guest_dropped, lg_policy_dropped;
typedef struct { double tokens, burst; struct timespec last; } bucket;
static bucket lg_guest = { DH_LOG_BURST, DH_LOG_BURST, { 0, 0 } }, lg_policy = { DH_LOG_POLICY_BURST, DH_LOG_POLICY_BURST, { 0, 0 } };
static int lg_fd = 2; // the tests point it elsewhere

static void put_line(const char *s, size_t n) { while (n) { ssize_t w = write(lg_fd, s, n); if (w <= 0) return; s += w; n -= (size_t)w; } } // a dead reader: the line is lost

static void *writer(void *a)
{
	(void)a;
	for (;;) {
		char line[DH_LOG_LINE], sum[3][96]; size_t len = 0; int ns = 0; unsigned long lost, g, p;
		struct timespec until; clock_gettime(CLOCK_REALTIME, &until); until.tv_sec += 1;
		pthread_mutex_lock(&lg_mu);
		while (!lg_n) if (pthread_cond_timedwait(&lg_more, &lg_mu, &until)) break; // a second passes: the counters of dropped lines are reported then, at most once a second
		lost = lg_lost; g = lg_guest_dropped; p = lg_policy_dropped; lg_lost = lg_guest_dropped = lg_policy_dropped = 0;
		if (lg_n) { len = lg_len[lg_head]; memcpy(line, lg_q[lg_head], len); lg_head = (lg_head + 1) % DH_LOG_QUEUE; lg_n--; }
		lg_busy = 1;
		pthread_mutex_unlock(&lg_mu);
		if (lost) snprintf(sum[ns++], sizeof sum[0], "dh-provider: %lu log lines lost, nobody read the log\n", lost);
		if (g) snprintf(sum[ns++], sizeof sum[0], "dh-provider: %lu messages of guests not logged\n", g);
		if (p) snprintf(sum[ns++], sizeof sum[0], "dh-provider: %lu policy disconnects not logged\n", p);
		for (int i = 0; i < ns; i++) put_line(sum[i], strlen(sum[i]));
		if (len) put_line(line, len);
		pthread_mutex_lock(&lg_mu);
		lg_busy = 0;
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
	if ((size_t)n >= sizeof l) n = (int)sizeof l - 1;
	if (!n || l[n - 1] != '\n') { if ((size_t)n == sizeof l - 1) n--; l[n++] = '\n'; }
	pthread_mutex_lock(&lg_mu);
	start_writer();
	if (!lg_started || lg_n >= DH_LOG_QUEUE) lg_lost++;
	else { unsigned i = (lg_head + lg_n++) % DH_LOG_QUEUE; memcpy(lg_q[i], l, (size_t)n); lg_len[i] = (unsigned char)n; }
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
	if ((ok = b->tokens >= 1)) b->tokens -= 1; else { (*dropped)++; start_writer(); } // no wake: the writer reports the count when its second is over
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
	while ((lg_n || lg_busy) && lg_started) if (pthread_cond_timedwait(&lg_done, &lg_mu, &until)) break;
	ok = !(lg_n || lg_busy);
	pthread_mutex_unlock(&lg_mu);
	return ok;
}

void dh_log_set_burst(double lines) { pthread_mutex_lock(&lg_mu); lg_guest.tokens = lg_guest.burst = lines; lg_policy.tokens = lg_policy.burst = lines; pthread_mutex_unlock(&lg_mu); }
