// Copyright (C) 2026 Darling contributors
//
// The guest memory of the host-side tests of the 68k engine (m68k_engine.c, m68k_sane.c, m68k_sane_pack.c).
//
// Without M68K_TEST_WINDOW a guest address is the host address, and the memory is mapped at a fixed low address. With it
// the guest's addresses are not the host's: the guest memory is a window of 4 GiB and a guard page, a PROT_NONE reservation
// that the engine's m68k_create_window is given, and every access of the test to guest memory goes through G(a). This is the
// mode for macOS, where nothing can be mapped below 4 GiB.
#ifndef M68K_TEST_WINDOW_H
#define M68K_TEST_WINDOW_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
#include "emu_m68k.h"

// The host address of the guest address a, and the creation of an engine
#ifdef M68K_TEST_WINDOW
#include "emu_m68k_window.h"
static uintptr_t window;
static uint64_t window_size;
#define G(a) ((void*) (window + (uintptr_t) (a)))
#define CREATE(model, lowmem, stubs, nstubs) m68k_create_window(model, window, window_size, lowmem, stubs, nstubs)
#else
#define G(a) ((void*) (uintptr_t) (a))
#define CREATE(model, lowmem, stubs, nstubs) m68k_create(model, lowmem, stubs, nstubs)
#endif

static void* map(uint32_t at, size_t size)
{
#ifdef M68K_TEST_WINDOW
	// inside the reservation, over its PROT_NONE pages
	return mmap(G(at), size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
#else
	return mmap(G(at), size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE,
		-1, 0);
#endif
}

// Maps `size` bytes of guest memory at the first of the n addresses that the process has free, in a new window if there is
// one. Returns the guest address, or 0 with a message if there is no room.
static uint32_t map_guest(const uint32_t* bases, size_t n, size_t size)
{
#ifdef M68K_TEST_WINDOW
	// 4 GiB for the guest's addresses and a page after them, all PROT_NONE, wherever the host has room. The window starts a
	// few pages into the reservation, so that its base is not a multiple of 4 GiB: a guest address then differs from the low
	// 32 bits of its host address, as it does for any base the engine is given.
	const size_t page_size = (size_t) sysconf(_SC_PAGESIZE);
	const size_t lead = 0x123u * page_size;
	window_size = (1ull << 32) + page_size;
	void* reserved = mmap(NULL, lead + window_size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
	if (reserved == MAP_FAILED)
	{
		printf("FAIL: reserving the window\n");
		return 0;
	}
	window = (uintptr_t) reserved + lead;
	if ((uint32_t) window == 0)
	{
		printf("FAIL: the window's base is a multiple of 4 GiB\n");
		return 0;
	}
#endif
	for (size_t i = 0; i < n; i++)
	{
		void* p = map(bases[i], size);
		if (p == G(bases[i]))
			return bases[i];
		if (p != MAP_FAILED)
			munmap(p, size);
	}
	printf("FAIL: no guest memory\n");
	return 0;
}

#endif
