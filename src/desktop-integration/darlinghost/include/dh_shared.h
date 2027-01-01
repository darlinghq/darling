// SPDX-License-Identifier: GPL-3.0-only
// dh_shared: the only way to copy to and from memory that a guest can write. Internal, not installed. Header-only and freestanding.
//
// A guest that holds a writable entry can change the cache mode of the whole memory object at any time, under the mapping of the
// provider (tests/dh_hostile.h, tests/shared.sh). There an unaligned access ends the process in SIGBUS, and an atomic read-modify-write
// in SIGBUS or SIGILL, so one guest would end the provider for all. Rules for a provider on such memory:
//   - only naturally aligned loads and stores of 1 or sizeof(size_t) bytes (4 or 8): these functions, and the aligned index words of
//     dh_ring.h (acquire loads, release stores);
//   - no memcpy, memset, structure copy, bit-field, atomic add, exchange or compare-exchange, and no Apple framework call on it: copy out
//     first, work on the private copy;
//   - each value is read once into private memory, then checked.
// The shared side goes through volatile pointers, so that the compiler neither merges the accesses nor turns the loop into a memcpy; the
// private side may have any alignment. Bytes up to the next word boundary of the shared side, then words, then bytes. Two
// directions, because the direction decides which side is aligned.
#ifndef DH_SHARED_H
#define DH_SHARED_H
#include <stddef.h>
#include <stdint.h>

#define DH_SHARED_WORD sizeof(size_t)

// n bytes from shared memory into private memory.
static inline void dh_shared_out(void *priv, const void *shared, size_t n)
{
	uint8_t *d = (uint8_t *)priv;
	const volatile uint8_t *s = (const volatile uint8_t *)shared;
	for (; n && ((uintptr_t)s & (DH_SHARED_WORD - 1)); n--) *d++ = *s++;
	for (; n >= DH_SHARED_WORD; n -= DH_SHARED_WORD, s += DH_SHARED_WORD, d += DH_SHARED_WORD) {
		size_t w = *(const volatile size_t *)s;
		__builtin_memcpy(d, &w, DH_SHARED_WORD); // private side, any alignment
	}
	for (; n; n--) *d++ = *s++;
	__asm__ volatile("" : : : "memory"); // the peer may write the source at any time: the caller's copy is not read from it again
}

// n bytes from private memory into shared memory.
static inline void dh_shared_in(void *shared, const void *priv, size_t n)
{
	volatile uint8_t *d = (volatile uint8_t *)shared;
	const uint8_t *s = (const uint8_t *)priv;
	for (; n && ((uintptr_t)d & (DH_SHARED_WORD - 1)); n--) *d++ = *s++;
	for (; n >= DH_SHARED_WORD; n -= DH_SHARED_WORD, s += DH_SHARED_WORD, d += DH_SHARED_WORD) {
		size_t w;
		__builtin_memcpy(&w, s, DH_SHARED_WORD);
		*(volatile size_t *)d = w;
	}
	for (; n; n--) *d++ = *s++;
	__asm__ volatile("" : : : "memory");
}

static inline void dh_shared_zero(void *shared, size_t n)
{
	volatile uint8_t *d = (volatile uint8_t *)shared;
	for (; n && ((uintptr_t)d & (DH_SHARED_WORD - 1)); n--) *d++ = 0;
	for (; n >= DH_SHARED_WORD; n -= DH_SHARED_WORD, d += DH_SHARED_WORD) *(volatile size_t *)d = 0;
	for (; n; n--) *d++ = 0;
	__asm__ volatile("" : : : "memory");
}
#endif
