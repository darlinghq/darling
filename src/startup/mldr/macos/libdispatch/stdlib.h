/* SPDX-License-Identifier: GPL-3.0-only */
/* Clean-room wrapper around libSystem stdlib.h declaring getprogname (exported by libSystem.B.dylib). */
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
