/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal ISO C11 uchar.h providing size_t and opaque mbstate_t for libc++ headers. */
#ifndef LS_UCHAR_H
#define LS_UCHAR_H
#include <stddef.h>
typedef struct __mbstate_t {
	unsigned long long __opaque[16];
} __mbstate_t;
typedef __mbstate_t mbstate_t;
#endif
