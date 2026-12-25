// SPDX-License-Identifier: GPL-3.0-only
// Tests clock_gettime, strerror_r, and arc4random in the private libSystem (C2b T2).
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int ts_ge_ns(struct timespec a, struct timespec b, int64_t min_ns) {
	if (b.tv_sec < a.tv_sec) return 0;
	if (b.tv_sec == a.tv_sec) return (int64_t)(b.tv_nsec - a.tv_nsec) >= min_ns;
	if ((uint64_t)b.tv_sec - (uint64_t)a.tv_sec >= 2) return min_ns <= 1000000000LL;
	return ((int64_t)1000000000LL + b.tv_nsec - a.tv_nsec) >= min_ns;
}

static int ts_valid(struct timespec t) {
	return t.tv_nsec >= 0 && t.tv_nsec < 1000000000L;
}

static int thr_ok = 1;
static unsigned int thr_rand[4];

static void *worker(void *arg) {
	int tid = (int)(long)arg;
	char buf[64];
	int err = (tid & 1) ? ENOENT : 999;
	const char *want = (tid & 1) ? "No such file or directory" : "Unknown error: 999";
	int want_rc = (tid & 1) ? 0 : EINVAL;
	for (int i = 0; i < 2000; i++) {
		int rc = strerror_r(err, buf, sizeof buf);
		if (rc != want_rc || strcmp(buf, want) != 0) {
			__atomic_store_n(&thr_ok, 0, __ATOMIC_RELAXED);
			return 0;
		}
	}
	thr_rand[tid] = arc4random();
	return 0;
}

int main(void) {
	int clk_real = 0, clk_mono = 0, clk_bad = 0, err_ok = 0, rng_ok = 0;
	struct timespec rt, m0, m1, r0, r1, nap = { 0, 20000000L };

	if (clock_gettime(CLOCK_REALTIME, &rt) == 0 && rt.tv_sec > 1700000000 && ts_valid(rt))
		clk_real = 1;

	if (clock_gettime(CLOCK_MONOTONIC, &m0) == 0 && clock_gettime(CLOCK_MONOTONIC_RAW, &r0) == 0 &&
	    ts_valid(m0) && ts_valid(r0)) {
		int nondec = 1;
		struct timespec prev = m0, cur;
		for (int i = 0; i < 1000; i++) {
			if (clock_gettime(CLOCK_MONOTONIC, &cur) != 0 || !ts_valid(cur) || !ts_ge_ns(prev, cur, 0)) { nondec = 0; break; }
			prev = cur;
		}
		nanosleep(&nap, 0);
		if (clock_gettime(CLOCK_MONOTONIC, &m1) == 0 && clock_gettime(CLOCK_MONOTONIC_RAW, &r1) == 0 &&
		    ts_valid(m1) && ts_valid(r1) &&
		    nondec && ts_ge_ns(m0, m1, 15000000LL) && ts_ge_ns(r0, r1, 15000000LL))
			clk_mono = 1;
	}

	errno = 0;
	int rc_id = clock_gettime(99, &rt);
	int e_id = errno;
	errno = 0;
	int rc_null = clock_gettime(CLOCK_REALTIME, 0);
	int e_null = errno;
	if (rc_id == -1 && e_id == EINVAL && rc_null == -1 && e_null == EFAULT) clk_bad = 1;

	char buf[64], tiny[4], tiny2[4];
	const char *enoent = "No such file or directory";
	size_t elen = strlen(enoent);
	errno = 7;
	int r_ok = strerror_r(ENOENT, buf, sizeof buf);
	int ok_known = (r_ok == 0 && strcmp(buf, enoent) == 0 && errno == 7);
	int r_edge_fit = strerror_r(ENOENT, buf, elen + 1);
	int ok_edge_fit = (r_edge_fit == 0 && strcmp(buf, enoent) == 0);
	int r_edge_short = strerror_r(ENOENT, buf, elen);
	int ok_edges = (ok_edge_fit && r_edge_short == ERANGE && buf[elen - 1] == '\0');
	int r_unk = strerror_r(999, buf, sizeof buf);
	int ok_unk = (r_unk == EINVAL && strcmp(buf, "Unknown error: 999") == 0 && errno == 7);
	int r_neg = strerror_r(-1, buf, sizeof buf);
	int r_107 = strerror_r(107, buf, sizeof buf);
	int r_108 = strerror_r(108, buf, sizeof buf);
	int ok_bounds = (r_neg == EINVAL && r_107 == 0 && r_108 == EINVAL && errno == 7);
	tiny[3] = 'X';
	int r_tiny = strerror_r(ENOENT, tiny, sizeof tiny);
	int ok_tiny = (r_tiny == ERANGE && tiny[3] == '\0');
	tiny2[3] = 'X';
	int r_tiny_unk = strerror_r(999, tiny2, sizeof tiny2);
	int ok_tiny_unk = (r_tiny_unk == ERANGE && tiny2[3] == '\0');
	int r_zero = strerror_r(ENOENT, buf, 0);
	int r_null = strerror_r(ENOENT, 0, sizeof buf);
	if (ok_known && ok_edges && ok_unk && ok_bounds && ok_tiny && ok_tiny_unk && r_zero == ERANGE && r_null == ERANGE)
		err_ok = 1;

	unsigned int first = arc4random();
	int distinct = 0;
	for (int i = 0; i < 15; i++)
		if (arc4random() != first) distinct = 1;

	pthread_t th[4];
	for (long i = 0; i < 4; i++)
		if (pthread_create(&th[i], 0, worker, (void *)i) != 0) return 3;
	for (int i = 0; i < 4; i++) pthread_join(th[i], 0);
	if (distinct) {
		for (int i = 1; i < 4; i++)
			if (thr_rand[i] != thr_rand[0]) rng_ok = 1;
	}

	printf("sys: real %d mono %d bad %d err %d thr %d rng %d\n", clk_real, clk_mono, clk_bad, err_ok, thr_ok, rng_ok);
	return (clk_real && clk_mono && clk_bad && err_ok && thr_ok && rng_ok) ? 0 : 1;
}
