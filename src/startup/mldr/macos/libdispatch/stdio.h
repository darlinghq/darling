/* SPDX-License-Identifier: GPL-3.0-only */
/* Clean-room POSIX dprintf declaration for libdispatch compile probing. */
#ifndef LS_LD_STDIO_H
#define LS_LD_STDIO_H

#include_next <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif
int dprintf(int, const char *__restrict, ...);
#ifdef __cplusplus
}
#endif

#endif
