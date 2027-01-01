// SPDX-License-Identifier: GPL-3.0-only
// The provider (parent) writes and reads records of a byte ring in a region while the guest (child), which holds the writable entry,
// changes the cache mode of the region again and again: modes 1 to 7, in turn through the entry and through its own mapping.
// Usage: cache_live [SECONDS]. Ends 0 if the guest's changes worked, every record was right and no signal came.
// -DPLANT=1: a memcpy to an unaligned address of the region. -DPLANT=2: an atomic add. Both must end in a signal.
#include "dh_hostile.h"
#include "dh_ring.h"
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
extern char **environ;
#ifndef PLANT
#define PLANT 0
#endif
#define SIZE 65536u
#define WANT_CHANGES 70u // ten rounds of all modes, else the run proves nothing

static int guest(void) // its last shared word counts the changes that worked
{
	mach_port_array_t a; mach_msg_type_number_t n = 0; mach_vm_address_t m = 0;
	if (mach_ports_lookup(mach_task_self(), &a, &n) || !n) return 2;
	if (mach_vm_map(mach_task_self(), &m, SIZE, 0, VM_FLAGS_ANYWHERE, a[0], 0, 0, 3, 3, VM_INHERIT_NONE)) return 3;
	volatile uint32_t *count = (volatile uint32_t *)(m + SIZE - 4);
	for (unsigned i = 0; getppid() != 1; i++) { // ends with the provider
		if (!dh_hostile_cache(a[0], SIZE, 1 + i % 7, (int)(i & 1))) *count = *count + 1;
		usleep(200);
	}
	return 0;
}

int main(int argc, char **argv)
{
	if (argc > 2) return guest();
	int secs = argc > 1 ? atoi(argv[1]) : 5;
	mach_port_t e; memory_object_size_t z = SIZE; mach_vm_address_t a = 0; pid_t g; char *av[] = { argv[0], "guest", "-", 0 };
	if (mach_make_memory_entry_64(mach_task_self(), &z, 0, MAP_MEM_NAMED_CREATE | 3, &e, 0)) return 2;
	if (mach_vm_map(mach_task_self(), &a, SIZE, 0, VM_FLAGS_ANYWHERE, e, 0, 0, 3, 3, VM_INHERIT_NONE)) return 2;
	mach_ports_register(mach_task_self(), &e, 1); // a registered port survives posix_spawn; a memory entry as bootstrap port does not
	int sp = posix_spawn(&g, argv[0], 0, 0, av, environ);
	mach_ports_register(mach_task_self(), 0, 0);
	if (sp) return 2;
	uint32_t *head = (uint32_t *)a, *tail = (uint32_t *)(a + 128); uint8_t *data = (uint8_t *)a + 256 + 5; // an odd address
	dh_ring p, c; static uint8_t x[3000], y[3000]; unsigned long i = 0, wrong = 0;
	if (dh_ring_init_bytes(&p, DH_RING_PRODUCER, head, tail, data, 4096, 11) || dh_ring_init_bytes(&c, DH_RING_CONSUMER, head, tail, data, 4096, 11)) return 2;
	for (time_t end = time(0) + secs; time(0) < end && !wrong; )
		for (int j = 0; j < 1000 && !wrong; j++, i++) {
			uint32_t n = (uint32_t)(i * 37) % 2000, len, ready, done;
			for (unsigned k = 0; k < 32; k++) x[(i * 13 + k) % 2900] = (uint8_t)(i + k);
#if PLANT == 1
			memcpy(data + 1, x, 61);
#elif PLANT == 2
			__atomic_fetch_add((uint32_t *)(a + 40960), 1, __ATOMIC_SEQ_CST);
#endif
			wrong = dh_ring_write(&p, x + 1, x + 3, n, &done) || !done || dh_ring_peek(&c, y, &len, &ready) || !ready || len != n || memcmp(y, x + 1, 11)
				|| dh_ring_read(&c, y + 1, 2999) || memcmp(y + 1, x + 3, n);
			dh_shared_zero((uint8_t *)a + 40003, 77);
		}
	uint32_t changes = *(volatile uint32_t *)(a + SIZE - 4);
	kill(g, SIGKILL); waitpid(g, 0, 0);
	printf("%lu records, %lu wrong, %u cache mode changes\n", i, wrong, changes);
	return wrong || changes < WANT_CHANGES;
}
