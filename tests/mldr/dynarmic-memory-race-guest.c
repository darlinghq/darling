/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Guest loads and stores racing with munmap, mmap and mprotect of the same pages in another thread. Worker threads
// read and write words in a set of pages while a mutator thread unmaps, replaces and re-protects them. An access to a
// page that is gone or protected must raise SIGSEGV or SIGBUS in the guest at that address (the handler jumps back
// and counts it); nothing else may happen. Exits 0 after printing PASS, or the number of the first failed check.

#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

enum { PAGES = 16, WORKERS = 4, SECONDS = 3 };

static size_t page_size;
static uint8_t* region;
static int stop;
static unsigned long faults, accesses;

static __thread sigjmp_buf recover;
static __thread volatile int in_access;

static void fail(int check)
{
	char message[48];
	const int length = snprintf(message, sizeof(message), "FAIL %d\n", check);
	write(2, message, length);
	_exit(check);
}

static void on_fault(int signum, siginfo_t* info, void* context)
{
	(void)signum;
	(void)context;
	const uintptr_t address = (uintptr_t)info->si_addr;
	if (!in_access)
		fail(10);
	if (address < (uintptr_t)region || address >= (uintptr_t)region + PAGES * page_size)
		fail(11);
	in_access = 0;
	siglongjmp(recover, 1);
}

static uint64_t next_random(uint64_t* state)
{
	*state ^= *state << 13;
	*state ^= *state >> 7;
	*state ^= *state << 17;
	return *state;
}

static void* worker(void* context)
{
	uint64_t seed = (uintptr_t)context * 0x9e3779b97f4a7c15ULL + 1;
	unsigned long done = 0, faulted = 0;
	uint64_t sum = 0;
	while (!__atomic_load_n(&stop, __ATOMIC_RELAXED)) {
		const uint64_t r = next_random(&seed);
		volatile uint64_t* word = (volatile uint64_t*)(region + (r % PAGES) * page_size +
			((r >> 8) % (page_size / sizeof(uint64_t) - 8)) * sizeof(uint64_t));
		if (sigsetjmp(recover, 1) == 0) {
			in_access = 1;
			for (int i = 0; i < 64; ++i) {
				if ((r >> 32) & 1)
					word[i & 7] = r + i;
				else
					sum += word[i & 7];
			}
			in_access = 0;
			++done;
		} else {
			++faulted;
		}
	}
	__atomic_fetch_add(&faults, faulted, __ATOMIC_RELAXED);
	__atomic_fetch_add(&accesses, done, __ATOMIC_RELAXED);
	return (void*)(uintptr_t)sum;
}

static void remap(uint8_t* page)
{
	// Only this thread maps memory here, so the address is free again after munmap.
	if (mmap(page, page_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0) != page)
		fail(20);
}

static void* mutator(void* context)
{
	(void)context;
	uint64_t seed = 12345;
	struct timespec start, now;
	clock_gettime(CLOCK_MONOTONIC, &start);
	unsigned long changes = 0;
	do {
		const uint64_t r = next_random(&seed);
		uint8_t* page = region + (r % PAGES) * page_size;
		switch ((r >> 8) % 4) {
		case 0:
			if (munmap(page, page_size) != 0)
				fail(21);
			usleep(50);
			remap(page);
			break;
		case 1:
			if (mprotect(page, page_size, PROT_NONE) != 0)
				fail(22);
			usleep(50);
			if (mprotect(page, page_size, PROT_READ | PROT_WRITE) != 0)
				fail(23);
			break;
		case 2:
			if (mprotect(page, page_size, PROT_READ) != 0)
				fail(24);
			usleep(50);
			if (mprotect(page, page_size, PROT_READ | PROT_WRITE) != 0)
				fail(25);
			break;
		default:
			if (mmap(page, page_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0) != page)
				fail(26);
			break;
		}
		++changes;
		clock_gettime(CLOCK_MONOTONIC, &now);
	} while (now.tv_sec - start.tv_sec < SECONDS);
	__atomic_store_n(&stop, 1, __ATOMIC_RELAXED);
	return (void*)changes;
}

int main(void)
{
	page_size = (size_t)getpagesize();
	region = mmap(NULL, PAGES * page_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (region == MAP_FAILED)
		fail(1);

	struct sigaction action;
	memset(&action, 0, sizeof(action));
	action.sa_sigaction = on_fault;
	action.sa_flags = SA_SIGINFO;
	sigemptyset(&action.sa_mask);
	if (sigaction(SIGSEGV, &action, NULL) != 0 || sigaction(SIGBUS, &action, NULL) != 0)
		fail(2);

	pthread_t workers[WORKERS], changer;
	for (uintptr_t i = 0; i < WORKERS; ++i) {
		if (pthread_create(&workers[i], NULL, worker, (void*)i) != 0)
			fail(3);
	}
	if (pthread_create(&changer, NULL, mutator, NULL) != 0)
		fail(4);
	void* changes;
	pthread_join(changer, &changes);
	for (int i = 0; i < WORKERS; ++i)
		pthread_join(workers[i], NULL);

	printf("accesses %lu faults %lu changes %lu\n", accesses, faults, (unsigned long)(uintptr_t)changes);
	if (!accesses)
		fail(5);
	if (!faults)
		fail(6);
	puts("PASS");
	return 0;
}
