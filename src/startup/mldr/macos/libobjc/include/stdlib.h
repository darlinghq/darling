/* SPDX-License-Identifier: GPL-3.0-only */
/* The private libSystem's stdlib.h plus the program-name variable libSystem exports (objc-block-trampolines.mm reads it). */
#ifndef LS_OBJC_STDLIB_H
#define LS_OBJC_STDLIB_H
#include_next <stdlib.h>
#ifdef __cplusplus
extern "C" {
#endif
extern const char *__progname;
#ifdef __cplusplus
}
#endif
#endif
