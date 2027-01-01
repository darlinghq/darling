// SPDX-License-Identifier: GPL-3.0-only
// Throughput of dh_ring.h: one producer thread and one consumer thread over a byte ring in ordinary memory, spinning. Usage: ring_bench RECORD_BYTES
// TOTAL_MIB [RUNS]. Prints the best of the runs in MiB/s. tests/ring.sh does not run it; it is how the cost of dh_shared.h was measured.
#include "dh_ring.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static uint32_t head[64], tail[64] __attribute__((aligned(128)));
static uint8_t *area;
static uint32_t cap, rec;
static uint64_t total;
static void *producer(void *a)
{
	dh_ring r; uint8_t *buf = calloc(1, rec); uint32_t done;
	(void)a;
	dh_ring_init_bytes(&r, DH_RING_PRODUCER, &head[0], &tail[0], area, cap, 0);
	for (uint64_t sent = 0; sent < total; ) { if (dh_ring_write(&r, 0, buf, rec, &done) || !done) continue; sent += rec; }
	free(buf);
	return 0;
}
int main(int argc, char **argv)
{
	uint32_t runs = argc > 3 ? (uint32_t)atoi(argv[3]) : 3; double best = 0;
	if (argc < 3) return 2;
	rec = (uint32_t)atoi(argv[1]); total = (uint64_t)atoi(argv[2]) << 20;
	cap = 1; while (cap < rec * 8 + 64) cap <<= 1;
	area = aligned_alloc(4096, cap);
	for (uint32_t i = 0; i < runs; i++) {
		dh_ring r; uint8_t *buf = malloc(rec); uint32_t len, ready; pthread_t t; struct timespec a, b;
		memset(head, 0, sizeof head); memset(tail, 0, sizeof tail);
		dh_ring_init_bytes(&r, DH_RING_CONSUMER, &head[0], &tail[0], area, cap, 0);
		clock_gettime(CLOCK_MONOTONIC, &a);
		pthread_create(&t, 0, producer, 0);
		for (uint64_t got = 0; got < total; ) {
			if (dh_ring_peek(&r, 0, &len, &ready) || !ready) continue;
			if (dh_ring_read(&r, buf, rec)) return 1;
			got += len;
		}
		pthread_join(t, 0);
		clock_gettime(CLOCK_MONOTONIC, &b);
		double s = (double)(b.tv_sec - a.tv_sec) + (double)(b.tv_nsec - a.tv_nsec) / 1e9, mib = (double)(total >> 20) / s;
		if (mib > best) best = mib;
		free(buf);
	}
	printf("record %u bytes: %.0f MiB/s (best of %u)\n", rec, best, runs);
	return 0;
}
