// Copyright (C) 2026 Lubos Dolezel
//
// The guest side of tests/mldr/ppc_native_copy.c, compiled for ppc32 to an object whose .text the test loads: the
// move of BlockMove (CarbonCore's LeafMove.h) and the screen comparison of HIToolbox (LeafCompare.h). Nothing here may
// need a relocation.
#include "LeafMove.h"

// a local memcmp: a call to the library's would need a relocation
static __attribute__((noinline)) int guest_memcmp(const void* a, const void* b, size_t count)
{
	const unsigned char *x = a, *y = b;
	for (size_t i = 0; i < count; i++)
	{
		if (x[i] != y[i])
			return x[i] - y[i];
	}
	return 0;
}
#define __builtin_memcmp guest_memcmp
#include "LeafCompare.h"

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

// the native compare call alone
__attribute__((noinline)) size_t guest_compare_call(const uint8_t* a, const uint8_t* b, size_t length)
{
	return ppcNativeCompare(a, b, length);
}

__attribute__((noinline)) size_t guest_prefix(const uint8_t* a, const uint8_t* b, size_t length)
{
	return leafNativeEqualPrefix(a, b, length);
}

__attribute__((noinline)) int guest_next_row(const uint8_t* a, const uint8_t* b, size_t rowBytes, int height)
{
	return leafNextDifferentRow(a, b, rowBytes, 0, height);
}

// the rows that syncDirect takes, in its order
__attribute__((noinline)) size_t guest_different_rows(const uint8_t* a, const uint8_t* b, size_t rowBytes, int height,
	uint32_t* rows)
{
	size_t count = 0;
	for (int y = 0; (y = leafNextDifferentRow(a, b, rowBytes, y, height)) < height; y++)
		rows[count++] = y;
	return count;
}

// for the benchmark: a screen of 480 rows as syncDirect takes it, `times` times
__attribute__((noinline)) int guest_screen_block(const uint8_t* a, const uint8_t* b, size_t rowBytes, unsigned long times)
{
	int different = 0;
	do
	{
		for (int y = 0; (y = leafNextDifferentRow(a, b, rowBytes, y, 480)) < 480; y++)
			different++;
		__asm__ volatile("" ::: "memory");
	} while (--times);
	return different;
}
