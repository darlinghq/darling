/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// The host heap below 4 GiB (emu/emu_lowheap32.h): the C library's allocation functions, replaced, hand out memory
// below 4 GiB once enabled; blocks from before keep their allocator; the heap fills up cleanly; threads and fork work.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <errno.h>
#include <malloc.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include "emu/emu_guest_alloc32.h"
#include "emu/emu_lowheap32.h"

static int failures;
static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static int low(const void* p)
{
	return p != NULL && (uintptr_t)p < EMU_GUEST32_TOP && emu_lowheap32_owns(p);
}

static void* g_hooked;
static size_t g_hooked_size;
static void hook(void* p, size_t size)
{
	g_hooked = p;
	g_hooked_size = size;
}

static void* churn(void* arg)
{
	(void)arg;
	for (int i = 0; i < 20000; i++) {
		char* p = malloc((size_t)(i % 2000) + 1);
		if (!low(p))
			return (void*)1;
		p[0] = 1;
		free(p);
	}
	return NULL;
}

int main(void)
{
	alarm(120); // a deadlock in the allocators is a failure, not a hang
	char* before = malloc(100);
	strcpy(before, "before");
	check(!emu_lowheap32_owns(before), "a block from before the low heap is the C library's");

	emu_lowheap32_enable();
	// The guest allocator's range table is the first thing a guest mapping allocates. It grows under the allocator's
	// lock, which the low heap takes (holding its own lock) to map memory, so it must not live in the low heap: a
	// thread growing it would wait for the low heap's lock while another thread holds that and waits for this one.
	void* first_map = emu_guest32_host_mmap(NULL, 65536, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	check(first_map != MAP_FAILED && !emu_lowheap32_owns(emu_guest32_default()->ranges),
		"the guest allocator's range table is not in the low heap");
	if (first_map != MAP_FAILED)
		emu_guest32_host_munmap(first_map, 65536);
	char* p = malloc(1000);
	check(low(p), "malloc returns memory below 4 GiB");
	char* dup = strdup("a string the C library allocates");
	check(low(dup), "the C library's own allocations (strdup) come from it too");
	int* z = calloc(1000, sizeof(int));
	int zero = low(z);
	for (int i = 0; z && i < 1000; i++)
		zero &= z[i] == 0;
	check(zero, "calloc: below 4 GiB and zeroed");
	void* aligned = NULL;
	check(posix_memalign(&aligned, 4096, 10000) == 0 && low(aligned) && ((uintptr_t)aligned & 4095) == 0,
		"posix_memalign: aligned and below 4 GiB");
	check(malloc_usable_size(p) >= 1000, "malloc_usable_size knows its blocks");
	char* grown = realloc(p, 100000);
	check(low(grown), "realloc keeps a low block low");
	before = realloc(before, 4000);
	check(before != NULL && strcmp(before, "before") == 0 && !emu_lowheap32_owns(before),
		"realloc and free of an earlier block go to the C library");
	free(before);
	free(grown);
	free(dup);
	free(z);
	free(aligned);

	emu_lowheap32_set_free_hook(hook);
	char* h = malloc(300);
	__asm__ volatile("" : : "r"(h) : "memory"); // the compiler must not drop the pair
	free(h);
	check(g_hooked == h && g_hooked_size >= 300, "the free hook sees a freed block");
	h = malloc(64);
	__asm__ volatile("" : : "r"(h) : "memory");
	g_hooked = NULL;
	char* moved = realloc(h, 1 << 20);
	__asm__ volatile("" : : "r"(moved) : "memory");
	check(g_hooked == h && moved != NULL, "and a block realloc may move");
	free(moved);
	emu_lowheap32_set_free_hook(NULL);

	pthread_t th[4];
	for (int i = 0; i < 4; i++)
		pthread_create(&th[i], NULL, churn, NULL);
	int threads_ok = 1;
	for (int i = 0; i < 4; i++) {
		void* r;
		pthread_join(th[i], &r);
		threads_ok &= r == NULL;
	}
	check(threads_ok, "4 threads allocate and free low blocks at once");

	pid_t pid = fork();
	if (pid == 0) {
		char* c = malloc(50000);
		_exit(low(c) ? 0 : 1);
	}
	int st;
	waitpid(pid, &st, 0);
	check(WIFEXITED(st) && WEXITSTATUS(st) == 0, "a forked child allocates from it");

	// Fill it: the host heap shares the guest's window, so it ends in NULL and ENOMEM, not a crash, and gives the
	// memory back when the blocks are freed.
	enum { CHUNK = 64 << 20, MAXCHUNKS = 64 };
	void* chunks[MAXCHUNKS];
	int n = 0, all_low = 1;
	errno = 0;
	while (n < MAXCHUNKS) {
		void* c = malloc(CHUNK);
		if (c == NULL)
			break;
		all_low &= low(c);
		chunks[n++] = c;
	}
	const int err = errno;
	printf("filled %d MiB of host heap (footprint %zu MiB)\n", n * 64, emu_lowheap32_footprint() >> 20);
	check(n < MAXCHUNKS && err == ENOMEM, "a full heap returns NULL with ENOMEM");
	check(all_low && n >= 16, "it holds at least 1 GiB, all below 4 GiB");
	for (int i = 0; i < n; i++)
		free(chunks[i]);
	check(emu_lowheap32_footprint() < (64u << 20), "freed big blocks go back to the guest allocator");
	void* again = malloc(CHUNK);
	check(low(again), "after that, a big block fits again");
	free(again);

	alarm(0);
	printf("%d failure(s)\n", failures);
	return failures ? 1 : 0;
}
