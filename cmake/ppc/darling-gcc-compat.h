/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Force-included into every file of the ppc slice, which is compiled with GCC while the headers
 * are written for clang: the clang-only feature tests and type qualifiers they use.
 */
#ifndef DARLING_GCC_COMPAT_H
#define DARLING_GCC_COMPAT_H

/*
 * clang's feature tests: GCC 14 and later have __has_feature and __has_extension built in and answer them for
 * what they support under clang's names (enumerator_attributes, ...); not for clang's atomics (see
 * DARLING_NO_INLINE_UNFAIR_LOCK below).
 */
#ifndef __has_feature
#define __has_feature(x) 0
#endif
#ifndef __has_extension
#define __has_extension(x) 0
#endif
#ifndef __has_warning
#define __has_warning(x) 0
#endif

/* Nullability qualifiers and annotations */
#define _Nonnull
#define _Nullable
#define _Null_unspecified
#define _Nullable_result
#define __nullable
#define __nonnull
#define __null_unspecified

/* limits.h of this tree names these only for the BSD/Darwin feature levels; the sources of Libm use them */
#ifndef LONG_LONG_MAX
#define LONG_LONG_MAX __LONG_LONG_MAX__
#define LONG_LONG_MIN (-__LONG_LONG_MAX__ - 1LL)
#endif

/*
 * Objective-C annotations of the headers that clang takes and GCC does not: they are annotations only, so
 * they expand to nothing (an empty entry in a property attribute list is a warning), or to the attribute
 * GCC calls the same thing.
 */
#if defined(__OBJC__) && !defined(__clang__)
#define nullable
#define nonnull
#define null_unspecified
#define null_resettable
#define __kindof
#define __covariant
#define __contravariant
#define strong retain
#define weak assign
#define unsafe_unretained assign
#define instancetype id
#define __bridge /* the ARC casts are plain casts without ARC */
#define __bridge_transfer
#define __bridge_retained
#define __block /* no Blocks: the variable is an ordinary one of the code that was a block body */
#define ObjectType id
#define KeyType id
#define ValueType id
#define UnitType id
#define ResultType id
#define CandidateType id
#endif

/* Interface Builder markers: clang has IBOutlet, IBAction and IBOutletCollection as built-in macros, GCC does not */
#if defined(__OBJC__) && !defined(__clang__)
#ifndef IBOutlet
#define IBOutlet
#endif
#ifndef IBAction
#define IBAction void
#endif
#ifndef IBOutletCollection
#define IBOutletCollection(ClassName)
#endif
#endif

/* The ppc slice has no libdispatch; code that can do without it tests this macro (and __BLOCKS__ for Blocks) */
#define DARLING_NO_LIBDISPATCH 1

/* The ppc slice has no os_log (libtrace); code that can log through it falls back to its plain paths */
#define DARLING_NO_OS_LOG 1

/* The ppc slice has no os_variant (libdarwin): the system is always an ordinary one */
#define DARLING_NO_OS_VARIANT 1

/* clang builtin without a GCC counterpart: a trap instruction stops the program the same way */
#define __builtin_debugtrap() __builtin_trap()

/* clang takes the C11 keyword in C++ too */
#if defined(__cplusplus) && !defined(__clang__)
#define _Static_assert static_assert
#endif

/* A storage class clang provides as a keyword */
#ifndef __private_extern__
#define __private_extern__ extern __attribute__((visibility("hidden")))
#endif

/*
 * clang's C11 atomic builtins, as used by <os/atomic_private.h> and friends, on top of the GCC
 * __atomic builtins they correspond to.
 */
#if !defined(__clang__) && defined(__cplusplus)
/* clang's C++ accepts _Atomic(T); in GCC's C++ the atomic builtins work on the plain type */
#define _Atomic(T) T
#endif

#ifndef __clang__
#define __c11_atomic_init(p, v)                         ((void)(*(p) = (v)))
#define __c11_atomic_thread_fence(order)                __atomic_thread_fence(order)
#define __c11_atomic_signal_fence(order)                __atomic_signal_fence(order)
#define __c11_atomic_is_lock_free(size)                 __atomic_is_lock_free(size, 0)
#define __c11_atomic_load(p, order)                     __atomic_load_n(p, order)
#define __c11_atomic_store(p, v, order)                 __atomic_store_n(p, v, order)
#define __c11_atomic_exchange(p, v, order)              __atomic_exchange_n(p, v, order)
#define __c11_atomic_compare_exchange_strong(p, expected, desired, success, failure) \
	__atomic_compare_exchange_n(p, expected, desired, 0, success, failure)
#define __c11_atomic_compare_exchange_weak(p, expected, desired, success, failure) \
	__atomic_compare_exchange_n(p, expected, desired, 1, success, failure)
#define __c11_atomic_fetch_add(p, v, order)             __atomic_fetch_add(p, v, order)
#define __c11_atomic_fetch_sub(p, v, order)             __atomic_fetch_sub(p, v, order)
#define __c11_atomic_fetch_and(p, v, order)             __atomic_fetch_and(p, v, order)
#define __c11_atomic_fetch_or(p, v, order)              __atomic_fetch_or(p, v, order)
#define __c11_atomic_fetch_xor(p, v, order)             __atomic_fetch_xor(p, v, order)
#endif

/* <stdatomic.h> of GCC has no Objective-C: the few C11 atomic types and operations that Foundation uses (seq_cst), as plain
 * types with the GCC __atomic builtins (the Foundation sources include <stdatomic.h> only for clang) */
#if defined(__OBJC__) && !defined(__cplusplus)
typedef volatile _Bool atomic_bool;
typedef volatile unsigned char atomic_uchar;
typedef volatile int atomic_int;
typedef volatile unsigned int atomic_uint;
typedef volatile long atomic_long;
typedef volatile unsigned long atomic_ulong;
/* the C11 type specifier, for structures that C sources share (same size and alignment as the plain type) */
#define _Atomic(T) volatile T
#define atomic_load(p) __atomic_load_n(p, __ATOMIC_SEQ_CST)
#define atomic_store(p, v) __atomic_store_n(p, v, __ATOMIC_SEQ_CST)
#define atomic_exchange(p, v) __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST)
#define atomic_fetch_add(p, v) __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST)
#define atomic_fetch_sub(p, v) __atomic_fetch_sub(p, v, __ATOMIC_SEQ_CST)
#define atomic_compare_exchange_strong(p, expected, desired) __atomic_compare_exchange_n(p, expected, desired, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)
#endif

/* clang names the current rounding mode of the floating point unit __builtin_flt_rounds(); GCC has no such builtin. The
 * rounding mode is the low two bits of the FPSCR, which are in the FLT_ROUNDS order for round-to-nearest (0 -> 1) and
 * toward-zero (1 -> 0) and agree for toward +infinity (2) and -infinity (3). */
#if defined(__ppc__) && !defined(__cplusplus) && !defined(__ASSEMBLER__)
static inline int __darling_flt_rounds(void)
{
	union { double d; unsigned int w[2]; } fpscr;
	__asm__ volatile ("mffs %0" : "=f" (fpscr.d));
	switch (fpscr.w[1] & 3) {
	case 0: return 1;
	case 1: return 0;
	default: return (int)(fpscr.w[1] & 3);
	}
}
#define __builtin_flt_rounds() __darling_flt_rounds()
#endif

#endif /* DARLING_GCC_COMPAT_H */
