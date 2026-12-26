/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal os/assumes.h for the private libSystem, written clean-room. */
#ifndef LS_OS_ASSUMES_H
#define LS_OS_ASSUMES_H

#ifndef __ASSEMBLER__
#include <stdint.h>
#include <os/base.h>

__BEGIN_DECLS

#ifdef __cplusplus
#define __LS_OS_ASSUMES_DECL(name, expr) auto name = (expr)
#else
#define __LS_OS_ASSUMES_DECL(name, expr) __typeof__(0 ? (expr) : (expr)) name = (expr)
#endif

#define os_assumes(expr) __extension__ ({ \
	__LS_OS_ASSUMES_DECL(__os_e, expr); \
	if (OS_EXPECT(!__os_e, 0)) { \
		__builtin_trap(); \
	} \
	__os_e; \
})

#define os_assumes_zero(expr) __extension__ ({ \
	__LS_OS_ASSUMES_DECL(__os_e, expr); \
	if (OS_EXPECT(__os_e != 0, 0)) { \
		__builtin_trap(); \
	} \
	__os_e; \
})

#define os_assumes_ctx(ctx, expr) os_assumes(expr)
#define os_assert(expr) ((void)os_assumes(expr))
#define os_assert_zero(expr) ((void)os_assumes_zero(expr))
#define os_crash(msg) __builtin_trap()

__END_DECLS
#endif

#endif
