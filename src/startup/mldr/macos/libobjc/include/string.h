/* SPDX-License-Identifier: GPL-3.0-only */
/* The private libSystem's string.h, with strings.h pulled in as Darwin does (objc4 calls fls through it). */
#ifndef LS_OBJC_STRING_H
#define LS_OBJC_STRING_H
#include_next <string.h>
#include <strings.h>
#endif
