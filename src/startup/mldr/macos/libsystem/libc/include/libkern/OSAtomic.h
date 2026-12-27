/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Darwin libkern/OSAtomic.h for the private libSystem, written clean-room over compiler atomic builtins. */
#ifndef LS_LIBKERN_OSATOMIC_H
#define LS_LIBKERN_OSATOMIC_H

#include <stdbool.h>
#include <stdint.h>
#include <sys/cdefs.h>

typedef int32_t OSSpinLock;
#define OS_SPINLOCK_INIT 0

static __inline__ void OSMemoryBarrier(void)
{
	__atomic_thread_fence(__ATOMIC_SEQ_CST);
}

static __inline__ bool OSAtomicCompareAndSwap32(int32_t oldv, int32_t newv, volatile int32_t *ptr)
{
	return __atomic_compare_exchange_n(ptr, &oldv, newv, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED);
}

static __inline__ bool OSAtomicCompareAndSwap32Barrier(int32_t oldv, int32_t newv, volatile int32_t *ptr)
{
	return __atomic_compare_exchange_n(ptr, &oldv, newv, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

static __inline__ bool OSAtomicCompareAndSwap64(int64_t oldv, int64_t newv, volatile int64_t *ptr)
{
	return __atomic_compare_exchange_n(ptr, &oldv, newv, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED);
}

static __inline__ bool OSAtomicCompareAndSwap64Barrier(int64_t oldv, int64_t newv, volatile int64_t *ptr)
{
	return __atomic_compare_exchange_n(ptr, &oldv, newv, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

static __inline__ bool OSAtomicCompareAndSwapPtr(void *oldv, void *newv, void *volatile *ptr)
{
	return __atomic_compare_exchange_n(ptr, &oldv, newv, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED);
}

static __inline__ bool OSAtomicCompareAndSwapPtrBarrier(void *oldv, void *newv, void *volatile *ptr)
{
	return __atomic_compare_exchange_n(ptr, &oldv, newv, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

static __inline__ int32_t OSAtomicAdd32(int32_t amt, volatile int32_t *ptr)
{
	return __atomic_add_fetch(ptr, amt, __ATOMIC_RELAXED);
}

static __inline__ int32_t OSAtomicAdd32Barrier(int32_t amt, volatile int32_t *ptr)
{
	return __atomic_add_fetch(ptr, amt, __ATOMIC_SEQ_CST);
}

static __inline__ int32_t OSAtomicIncrement32(volatile int32_t *ptr) { return OSAtomicAdd32(1, ptr); }
static __inline__ int32_t OSAtomicIncrement32Barrier(volatile int32_t *ptr) { return OSAtomicAdd32Barrier(1, ptr); }
static __inline__ int32_t OSAtomicDecrement32(volatile int32_t *ptr) { return OSAtomicAdd32(-1, ptr); }
static __inline__ int32_t OSAtomicDecrement32Barrier(volatile int32_t *ptr) { return OSAtomicAdd32Barrier(-1, ptr); }

static __inline__ int64_t OSAtomicAdd64(int64_t amt, volatile int64_t *ptr)
{
	return __atomic_add_fetch(ptr, amt, __ATOMIC_RELAXED);
}

static __inline__ int64_t OSAtomicAdd64Barrier(int64_t amt, volatile int64_t *ptr)
{
	return __atomic_add_fetch(ptr, amt, __ATOMIC_SEQ_CST);
}

__BEGIN_DECLS
void OSSpinLockLock(volatile OSSpinLock *lock);
bool OSSpinLockTry(volatile OSSpinLock *lock);
void OSSpinLockUnlock(volatile OSSpinLock *lock);
__END_DECLS

#endif
