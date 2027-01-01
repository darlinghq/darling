// Copyright (C) 2026 Lubos Dolezel
//
// libmalloc's nano zone in a 64-bit process: the kernel's "MallocNanoZone=1"
// apple string (or the environment variable MallocNanoZone=1) turns it on, so
// there is a "MallocHelperZone" and small blocks come from the nano zone's
// address range; MallocNanoZone=0 in the environment turns it off again. Then
// threads allocate, resize and free small blocks, also blocks that other
// threads allocated, and a forked child keeps allocating.
// Usage: malloc-nano-zone [expect-on|expect-off] [seconds]
#include <malloc/malloc.h>
#include <mach/mach.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	fflush(stdout);
	if (!ok)
		failures++;
}

#define THREADS 8
#define SLOTS 4096

static void* volatile shared[SLOTS];
static volatile int stop;
static volatile long errors;

static uint32_t next_random(uint32_t* state)
{
	*state ^= *state << 13;
	*state ^= *state >> 17;
	*state ^= *state << 5;
	return *state;
}

// Each block holds its size in its first byte and a fill pattern after it.
static void* new_block(size_t size)
{
	unsigned char* p = malloc(size);
	if (p == NULL)
		return NULL;
	p[0] = (unsigned char)size;
	memset(p + 1, 0x5a, size - 1);
	return p;
}

static int block_intact(const unsigned char* p)
{
	size_t size = p[0];
	for (size_t i = 1; i < size; i++)
		if (p[i] != 0x5a)
			return 0;
	return malloc_size(p) >= size;
}

static void* worker(void* arg)
{
	uint32_t state = (uint32_t)(uintptr_t)arg * 2654435761u + 1;
	while (!stop) {
		const uint32_t r = next_random(&state);
		const size_t slot = r % SLOTS;
		const size_t size = 2 + (next_random(&state) % 254);
		void* mine = new_block(size);
		if (mine == NULL) {
			errors++;
			continue;
		}
		// exchange with the slot: the old block may come from another thread
		void* old = __atomic_exchange_n(&shared[slot], mine, __ATOMIC_ACQ_REL);
		if (old) {
			if (!block_intact(old))
				errors++;
			if (r & 0x100) {
				// grow within and beyond the nano sizes
				unsigned char* grown = realloc(old, (r & 0x200) ? 200 : 1000);
				if (grown == NULL || !block_intact(grown))
					errors++;
				free(grown);
			} else {
				free(old);
			}
		}
	}
	return NULL;
}

int main(int argc, char** argv)
{
	const int expect_on = argc < 2 || strcmp(argv[1], "expect-off") != 0;
	const int seconds = argc > 2 ? atoi(argv[2]) : 3;

	// The zones malloc made: with the nano zone, it is the default zone ("DefaultMallocZone") and the zone it hands
	// larger blocks to is "MallocHelperZone".
	vm_address_t* zones = NULL;
	unsigned count = 0, helper = 0;
	malloc_get_all_zones(mach_task_self(), NULL, &zones, &count);
	for (unsigned i = 0; i < count; i++) {
		const malloc_zone_t* zone = (const malloc_zone_t*)zones[i];
		printf("zone %u: %s\n", i, zone->zone_name ? zone->zone_name : "(null)");
		if (zone->zone_name && strcmp(zone->zone_name, "MallocHelperZone") == 0)
			helper++;
	}
	void* small = malloc(16);
	void* big = malloc(4096);
	printf("malloc(16) at %p, malloc(4096) at %p\n", small, big);
	if (expect_on) {
		check(helper == 1, "the nano zone is on: there is a MallocHelperZone");
		check(((uintptr_t)small >> 44) == 6 && ((uintptr_t)big >> 44) != 6,
			"small blocks come from the nano zone's address range, large ones do not");
	} else {
		check(helper == 0 && ((uintptr_t)small >> 44) != 6, "the nano zone is off");
	}
	free(small);
	free(big);

	pthread_t threads[THREADS];
	for (int i = 0; i < THREADS; i++)
		pthread_create(&threads[i], NULL, worker, (void*)(uintptr_t)(i + 1));
	sleep(seconds);

	// a child of a process whose threads are allocating keeps a usable heap
	pid_t child = fork();
	if (child == 0) {
		for (int i = 0; i < 100000; i++) {
			void* p = new_block(2 + i % 254);
			if (p == NULL || !block_intact(p))
				_exit(2);
			free(p);
		}
		_exit(0);
	}
	int status = -1;
	waitpid(child, &status, 0);
	stop = 1;
	for (int i = 0; i < THREADS; i++)
		pthread_join(threads[i], NULL);
	check(WIFEXITED(status) && WEXITSTATUS(status) == 0, "a forked child allocates and frees");

	long bad = errors;
	for (size_t i = 0; i < SLOTS; i++) {
		if (shared[i]) {
			if (!block_intact(shared[i]))
				bad++;
			free(shared[i]);
		}
	}
	check(bad == 0, "every block kept its contents across threads, realloc and free");
	return failures ? 1 : 0;
}
