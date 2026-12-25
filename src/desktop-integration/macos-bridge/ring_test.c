// SPDX-License-Identifier: GPL-3.0-only
// Host test of the dmfb event ring: order, wrap, full ring, hostile counters, and a two-thread stress run.
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include "dmfb.h"

static dmfb_header H;
static int bad;
#define EXPECT(c, ...) do { if (!(c)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); bad++; } } while (0)

static dmfb_event ev(uint32_t code) { return (dmfb_event){DMFB_EV_KEY_DOWN, 0, 1, -2, code, 3, 0x1122334455667788ull}; }

static void order_and_wrap(void) {
	dmfb_ring_tx tx = {0};
	dmfb_event e, g;
	memset(&H, 0, sizeof H);
	for (uint32_t i = 0; i < 200; i++) { /* 200 > 3 * 64: the counters wrap the slots several times */
		e = ev(i);
		EXPECT(dmfb_ring_push(&H, &tx, &e) == 1, "push %u", i);
		EXPECT(dmfb_ring_pop(&H, &g) == 1, "pop %u", i);
		EXPECT(g.code == i && g.type == DMFB_EV_KEY_DOWN && g.x == 1 && g.y == -2 && g.mods == 3 && g.time_ns == e.time_ns, "fields %u", i);
	}
	EXPECT(dmfb_ring_pop(&H, &g) == 0, "empty ring pops 0");
}

static void full_ring(void) {
	dmfb_ring_tx tx = {0};
	dmfb_event e, g;
	memset(&H, 0, sizeof H);
	for (uint32_t i = 0; i < 64; i++) { e = ev(i); EXPECT(dmfb_ring_push(&H, &tx, &e) == 1, "fill %u", i); }
	e = ev(999);
	EXPECT(dmfb_ring_push(&H, &tx, &e) == 0, "65th push is dropped");
	EXPECT(dmfb_ring_push(&H, &tx, &e) == 0, "66th push is dropped");
	EXPECT(tx.dropped == 2 && tx.delivered == 64 && H.ring_dropped == 2, "counts %u %u %u", tx.dropped, tx.delivered, H.ring_dropped);
	EXPECT(dmfb_ring_pop(&H, &g) == 1 && g.code == 0, "the oldest event survived, code %u", g.code);
	e = ev(1000);
	EXPECT(dmfb_ring_push(&H, &tx, &e) == 1, "one slot freed, push works");
	for (uint32_t i = 1; i < 64; i++) EXPECT(dmfb_ring_pop(&H, &g) == 1 && g.code == i, "order %u", i);
	EXPECT(dmfb_ring_pop(&H, &g) == 1 && g.code == 1000, "last event");
}

static void hostile_counters(void) {
	dmfb_ring_tx tx = {0};
	dmfb_event e = ev(1), g;
	memset(&H, 0, sizeof H);
	H.ring_tail = 5; /* the guest claims to have read events that were never pushed */
	EXPECT(dmfb_ring_push(&H, &tx, &e) == -1, "tail ahead of head is rejected");
	EXPECT(tx.delivered == 0 && H.ring_head == 0, "nothing delivered after a bad tail");
	memset(&H, 0, sizeof H);
	tx.head = 70;
	H.ring_head = 70; /* a lying bridge: head - tail = 70 > 64 */
	EXPECT(dmfb_ring_pop(&H, &g) == -1, "head more than a ring ahead of tail is rejected");
	H.ring_head = 65;
	H.ring_tail = 0;
	EXPECT(dmfb_ring_pop(&H, &g) == -1, "head - tail = 65 is rejected");
	H.ring_head = 64;
	EXPECT(dmfb_ring_pop(&H, &g) == 1, "head - tail = 64 is valid");
}

#define N 200000u
static void *producer(void *arg) {
	dmfb_ring_tx tx = {0};
	(void)arg;
	for (uint32_t i = 0; i < N;) {
		dmfb_event e = ev(i);
		int r = dmfb_ring_push(&H, &tx, &e);
		if (r < 0) { puts("FAIL producer: tail invalid"); bad++; return 0; }
		if (r == 1) i++;
	}
	return 0;
}

static void stress(void) {
	pthread_t t;
	dmfb_event g;
	uint32_t next = 0;
	memset(&H, 0, sizeof H);
	pthread_create(&t, 0, producer, 0);
	while (next < N) {
		int r = dmfb_ring_pop(&H, &g);
		if (r < 0) { puts("FAIL consumer: head invalid"); bad++; break; }
		if (r == 1) {
			if (g.code != next || g.time_ns != 0x1122334455667788ull || g.y != -2) { printf("FAIL stress: got %u want %u\n", g.code, next); bad++; break; }
			next++;
		}
	}
	pthread_join(t, 0);
	EXPECT(next == N, "all %u events arrived, got %u", N, next);
}

int main(void) {
	order_and_wrap();
	full_ring();
	hostile_counters();
	stress();
	if (!bad) puts("  ok: ring order, wrap, full ring, hostile counters, two-thread stress");
	return bad != 0;
}
