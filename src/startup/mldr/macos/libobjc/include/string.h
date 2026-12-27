/* SPDX-License-Identifier: GPL-3.0-only */
/* The private libSystem's string.h, with strings.h pulled in as Darwin does (objc4 calls fls through it). strings.h has no C++ guard, so
 * its declarations get C linkage here. */
#ifndef LS_OBJC_STRING_H
#define LS_OBJC_STRING_H
#include_next <string.h>
#ifdef __cplusplus
extern "C" {
#endif
#include <strings.h>
#ifdef __cplusplus
}
#endif
#endif
