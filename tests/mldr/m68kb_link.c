// Copyright (C) 2026 Darling contributors
//
// Test that the engine, linked into a host executable as its prelinked object, leaves the host's C++ allocator alone. The engine
// defines every global operator new and delete (emu_m68k_alloc.cpp, each allocation its own mmap of 64 KiB or more), which is safe
// only while they are not exported. Here the host (m68kb_link_new.cpp) makes 1000 `new` and `delete` of its own, with a context
// alive so that the engine is in the process: the engine's count of its own allocations (m68k_alloc_count) must not move, and the
// host's small blocks must be close together, not a mapping each. macOS only.
#include "m68kb_test.h"

extern uint64_t m68k_alloc_count(void);
extern void host_new_blocks(char** blocks, int n);
extern void host_delete_blocks(char** blocks, int n);

int main(void)
{
	if (!map_window())
		return 1;
	open_shim();
	const uint32_t h = create(M68K_MODEL_68020);
	const uint64_t before = m68k_alloc_count();
	check(before > 0, "the engine allocated something of its own (else this counts nothing)");
	static char* blocks[1000];
	host_new_blocks(blocks, 1000);
	check(m68k_alloc_count() == before, "1000 new of the host did not go to the engine's allocator");
	size_t near = 0;
	for (int i = 1; i < 1000; i++)
	{
		const uintptr_t a = (uintptr_t) blocks[i], b = (uintptr_t) blocks[i - 1];
		if ((a > b ? a - b : b - a) < 65536)
			near++;
	}
	check(near > 900, "the host's small blocks are the host's (close together), not a mapping each");
	host_delete_blocks(blocks, 1000);
	check(m68k_alloc_count() == before, "and the delete did not either");
	m68kb_destroy(h);
	if (atomic_load(&failures))
	{
		printf("%d check(s) failed\n", atomic_load(&failures));
		return 1;
	}
	printf("PASS m68kb_link\n");
	return 0;
}
