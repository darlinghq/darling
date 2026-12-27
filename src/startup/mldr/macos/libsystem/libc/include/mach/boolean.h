/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach boolean.h for the private libSystem, written clean-room from public Mach ABI types. */
#ifndef LS_MACH_BOOLEAN_H
#define LS_MACH_BOOLEAN_H

typedef int boolean_t;
#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

#endif
