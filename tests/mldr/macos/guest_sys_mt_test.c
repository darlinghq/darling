/* SPDX-License-Identifier: GPL-3.0-only */
/* The fd table of guest_sys.c under threads, built with ThreadSanitizer (guest_sys_mt.sh). Without an argument: open, dup,
 * dup2, fcntl, pipe and close at once, the threads meeting on the same dup2 targets; afterwards the table lists what the
 * kernel has open. guest_sys_mt_test dup2|close|own_fd|host_fd: one writer of the table against a reader of it. After each
 * change the writer waits, through relaxed atomics, which order nothing, until the reader has looked; a lock missing from
 * that function is then a race in every run. */
#include "guest_sys.h"
#include "gmem.h"

#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>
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

static void *reader(void *arg)
{
	(void)arg;
	while (atomic_load_explicit(&g_writing, memory_order_relaxed)) {
		(void)guest_sys_host_fd(&gs, g_read, 0);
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
	if (!strcmp(g_storm, "own_fd")) { /* every open below gets the lowest free descriptor, this one */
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
		if (guest_sys_dup2(&gs, g_a, TARGET, &out)) die("dup2");
		if (!strcmp(g_storm, "close") && guest_sys_close(&gs, TARGET)) die("close");
	}
	wait_for_read();
	atomic_store_explicit(&g_writing, 0, memory_order_relaxed);
	pthread_join(p, 0);
	printf("ok guest_sys_mt %s\n", g_storm);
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
