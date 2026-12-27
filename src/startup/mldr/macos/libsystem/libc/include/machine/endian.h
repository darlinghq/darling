/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal machine/endian.h for the private libSystem, written clean-room from compiler predefined macros. */
#ifndef LS_MACHINE_ENDIAN_H
#define LS_MACHINE_ENDIAN_H

#define LITTLE_ENDIAN 1234
#define BIG_ENDIAN    4321
#define PDP_ENDIAN    3412

#if defined(__BIG_ENDIAN__) || (defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
#define BYTE_ORDER BIG_ENDIAN
#else
#define BYTE_ORDER LITTLE_ENDIAN
#endif

#endif
