/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal clean-room os/atomic_private.h over C11 <stdatomic.h> for libdispatch compile probing. */
#ifndef LS_LD_OS_ATOMIC_PRIVATE_H
#define LS_LD_OS_ATOMIC_PRIVATE_H

#include <stdatomic.h>
#include <stdbool.h>
#include <os/base.h>

#ifndef memory_order_dependency
#define memory_order_dependency memory_order_acquire
#endif

#ifndef os_atomic
#define os_atomic(type) type _Atomic volatile
#endif

#ifndef _os_atomic_c11_atomic
#define _os_atomic_c11_atomic(p) ((__typeof__(*(p)) _Atomic *)(p))
#endif

#ifndef _os_atomic_basetypeof
#define _os_atomic_basetypeof(p) \
	__typeof__(atomic_load_explicit(_os_atomic_c11_atomic(p), memory_order_relaxed))
#endif

#define os_atomic_load(p, m) atomic_load_explicit(_os_atomic_c11_atomic(p), memory_order_##m)
#define os_atomic_store(p, v, m) atomic_store_explicit(_os_atomic_c11_atomic(p), (v), memory_order_##m)
#define os_atomic_load_wide(p, m) os_atomic_load(p, m)
#define os_atomic_store_wide(p, v, m) os_atomic_store(p, v, m)
#define os_atomic_load_with_dependency_on(p, e) \
	({ (void)(e); os_atomic_load(p, acquire); })
#define os_atomic_xchg(p, v, m) atomic_exchange_explicit(_os_atomic_c11_atomic(p), (v), memory_order_##m)
#define os_atomic_cmpxchg(p, e, v, m) \
	({ _os_atomic_basetypeof(p) __ls_e = (e); \
	   atomic_compare_exchange_strong_explicit(_os_atomic_c11_atomic(p), &__ls_e, (v), memory_order_##m, memory_order_relaxed); })
#define os_atomic_cmpxchgv(p, e, v, g, m) \
	({ _os_atomic_basetypeof(p) __ls_e = (e); \
	   bool __ls_ok = atomic_compare_exchange_strong_explicit(_os_atomic_c11_atomic(p), &__ls_e, (v), memory_order_##m, memory_order_relaxed); \
	   *(g) = __ls_e; __ls_ok; })
#define os_atomic_cmpxchgvw(p, e, v, g, m) \
	({ _os_atomic_basetypeof(p) __ls_e = (e); \
	   bool __ls_ok = atomic_compare_exchange_weak_explicit(_os_atomic_c11_atomic(p), &__ls_e, (v), memory_order_##m, memory_order_relaxed); \
	   *(g) = __ls_e; __ls_ok; })

#define os_atomic_add(p, v, m) ({ _os_atomic_basetypeof(p) __ls_v = (v); atomic_fetch_add_explicit(_os_atomic_c11_atomic(p), __ls_v, memory_order_##m) + __ls_v; })
#define os_atomic_add_orig(p, v, m) atomic_fetch_add_explicit(_os_atomic_c11_atomic(p), (v), memory_order_##m)
#define os_atomic_sub(p, v, m) ({ _os_atomic_basetypeof(p) __ls_v = (v); atomic_fetch_sub_explicit(_os_atomic_c11_atomic(p), __ls_v, memory_order_##m) - __ls_v; })
#define os_atomic_sub_orig(p, v, m) atomic_fetch_sub_explicit(_os_atomic_c11_atomic(p), (v), memory_order_##m)
#define os_atomic_and(p, v, m) ({ _os_atomic_basetypeof(p) __ls_v = (v); atomic_fetch_and_explicit(_os_atomic_c11_atomic(p), __ls_v, memory_order_##m) & __ls_v; })
#define os_atomic_and_orig(p, v, m) atomic_fetch_and_explicit(_os_atomic_c11_atomic(p), (v), memory_order_##m)
#define os_atomic_or(p, v, m) ({ _os_atomic_basetypeof(p) __ls_v = (v); atomic_fetch_or_explicit(_os_atomic_c11_atomic(p), __ls_v, memory_order_##m) | __ls_v; })
#define os_atomic_or_orig(p, v, m) atomic_fetch_or_explicit(_os_atomic_c11_atomic(p), (v), memory_order_##m)
#define os_atomic_xor(p, v, m) ({ _os_atomic_basetypeof(p) __ls_v = (v); atomic_fetch_xor_explicit(_os_atomic_c11_atomic(p), __ls_v, memory_order_##m) ^ __ls_v; })
#define os_atomic_xor_orig(p, v, m) atomic_fetch_xor_explicit(_os_atomic_c11_atomic(p), (v), memory_order_##m)
#define os_atomic_inc(p, m) os_atomic_add(p, 1, m)
#define os_atomic_inc_orig(p, m) os_atomic_add_orig(p, 1, m)
#define os_atomic_dec(p, m) os_atomic_sub(p, 1, m)
#define os_atomic_dec_orig(p, m) os_atomic_sub_orig(p, 1, m)

#define os_atomic_thread_fence(m) atomic_thread_fence(memory_order_##m)
#define os_atomic_maximally_synchronizing_barrier() atomic_thread_fence(memory_order_seq_cst)
#define os_atomic_clear_exclusive() ((void)0)
#define os_atomic_rmw_loop_give_up(expr) ({ expr; break; })
#define os_atomic_rmw_loop(p, ov, nv, m, ...) ({ \
	bool __ls_res = false; \
	__typeof__(p) __ls_p = (p); \
	ov = os_atomic_load(__ls_p, relaxed); \
	do { \
		__VA_ARGS__; \
		__ls_res = atomic_compare_exchange_weak_explicit(_os_atomic_c11_atomic(__ls_p), &ov, nv, memory_order_##m, memory_order_relaxed); \
	} while (!__ls_res); \
	__ls_res; \
})
#define os_atomic_rmw_loop2o(p, f, ov, nv, m, ...) os_atomic_rmw_loop(&(p)->f, ov, nv, m, __VA_ARGS__)

#define os_atomic_std_type(p, m) memory_order_##m
/* Safe only while memory_order_dependency is mapped to memory_order_acquire above. */
#define os_atomic_force_dependency_on(p, e) ({ (void)(e); (p); })
#define os_atomic_inject_dependency(p, e) ({ (void)(e); (p); })
#define os_atomic_acquire_barrier() atomic_thread_fence(memory_order_acquire)
#define os_atomic_release_barrier() atomic_thread_fence(memory_order_release)
#define os_atomic_seq_cst_barrier() atomic_thread_fence(memory_order_seq_cst)

#endif
