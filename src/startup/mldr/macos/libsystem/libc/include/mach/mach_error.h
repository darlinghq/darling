/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach mach_error.h for the private libSystem, written clean-room. */
#ifndef LS_MACH_ERROR_H
#define LS_MACH_ERROR_H

#include <sys/cdefs.h>
#include <mach/error.h>
#include <mach/kern_return.h>

typedef kern_return_t mach_error_t;
typedef mach_error_t (*mach_error_fn_t)(void);

__BEGIN_DECLS
char *mach_error_string(mach_error_t error_value);
void mach_error(const char *str, mach_error_t error_value);
__END_DECLS

#endif
