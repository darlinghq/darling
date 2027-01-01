// Copyright (C) 2026 Darling contributors
//
// The host's own C++ allocations, for m68kb_link.c: plain operator new[] and delete[] of the host executable.
#include <cstddef>

extern "C" void host_new_blocks(char** blocks, int n)
{
	for (int i = 0; i < n; i++)
		blocks[i] = new char[24];
}

extern "C" void host_delete_blocks(char** blocks, int n)
{
	for (int i = 0; i < n; i++)
		delete[] blocks[i];
}
