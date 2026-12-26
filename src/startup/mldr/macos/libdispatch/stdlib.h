/* SPDX-License-Identifier: GPL-3.0-only */
/* Clean-room BSD getprogname declaration for libdispatch compile probing. */
#ifndef LS_LD_STDLIB_H
#define LS_LD_STDLIB_H

#include_next <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif
const char *getprogname(void);
#ifdef __cplusplus
}
#endif

#endif
