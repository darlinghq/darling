/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal checked-arithmetic os/overflow.h for the private libSystem, using compiler overflow builtins. */
#ifndef LS_OS_OVERFLOW_H
#define LS_OS_OVERFLOW_H

#include <stdbool.h>
#include <os/base.h>

#define os_add_overflow(a, b, res) __builtin_add_overflow((a), (b), (res))
#define os_sub_overflow(a, b, res) __builtin_sub_overflow((a), (b), (res))
#define os_mul_overflow(a, b, res) __builtin_mul_overflow((a), (b), (res))

#define os_add3_overflow(a, b, c, res) __extension__ ({ \
	__typeof__(*(res)) __os_tmp = 0; \
	bool __os_o1 = os_add_overflow((a), (b), &__os_tmp); \
	bool __os_o2 = os_add_overflow(__os_tmp, (c), (res)); \
	(bool)(__os_o1 | __os_o2); \
})

#define os_inc_overflow(ptr) __extension__ ({ \
	__typeof__(ptr) __os_p = (ptr); \
	os_add_overflow(*__os_p, 1, __os_p); \
})

#define os_dec_overflow(ptr) __extension__ ({ \
	__typeof__(ptr) __os_p = (ptr); \
	os_sub_overflow(*__os_p, 1, __os_p); \
})

#endif
