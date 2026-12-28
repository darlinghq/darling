// Copyright (C) 2026 Lubos Dolezel
//
// The guest side of tests/mldr/ppc_native_copy.c, compiled for ppc32 to an object whose .text the test loads: the
// move of BlockMove (CarbonCore's LeafMove.h). Nothing here may need a relocation.
#include "LeafMove.h"

__attribute__((noinline)) void guest_move(const void* src, void* dst, size_t count)
{
	ppcLeafMove(src, dst, count);
}

// the native copy call alone
__attribute__((noinline)) size_t guest_native(unsigned char* dst, const unsigned char* src, size_t count)
{
	return ppcNativeCopy(dst, src, count);
}

// the same move `times` times, for the benchmark
__attribute__((noinline)) void guest_repeat(const void* src, void* dst, size_t count, unsigned long times)
{
	do
	{
		ppcLeafMove(src, dst, count);
		__asm__ volatile("" ::: "memory");
	} while (--times);
}

__attribute__((noinline)) void guest_native_repeat(unsigned char* dst, const unsigned char* src, size_t count,
	unsigned long times)
{
	do
		ppcNativeCopy(dst, src, count);
	while (--times);
}
