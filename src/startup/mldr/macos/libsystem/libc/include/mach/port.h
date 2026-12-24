/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach port.h for the private libSystem, written clean-room from public Mach port ABI constants. */
#ifndef LS_MACH_PORT_H
#define LS_MACH_PORT_H

#include <stdint.h>
#include <mach/std_types.h>

typedef uint32_t mach_port_name_t;
#ifndef _LS_MACH_PORT_T_DEFINED
#define _LS_MACH_PORT_T_DEFINED
typedef mach_port_name_t mach_port_t;
#endif
typedef mach_port_t *mach_port_array_t;
typedef mach_port_name_t *mach_port_name_array_t;
typedef uint32_t mach_port_right_t;
typedef uint32_t mach_port_type_t;
typedef int mach_port_delta_t;
typedef uint32_t mach_port_urefs_t;
typedef uint32_t mach_port_seqno_t;
typedef uint64_t mach_port_context_t;
typedef uint32_t mach_port_mscount_t;
typedef uint32_t mach_port_msgcount_t;

#define MACH_PORT_NULL ((mach_port_t)0)
#define MACH_PORT_DEAD ((mach_port_t)~0u)
#define MACH_PORT_VALID(name) ((name) != MACH_PORT_NULL && (name) != MACH_PORT_DEAD)
#define MACH_PORT_INDEX(name) ((name) >> 8)

#define MACH_PORT_RIGHT_SEND      0
#define MACH_PORT_RIGHT_RECEIVE   1
#define MACH_PORT_RIGHT_SEND_ONCE 2
#define MACH_PORT_RIGHT_PORT_SET  3
#define MACH_PORT_RIGHT_DEAD_NAME 4
#define MACH_PORT_RIGHT_LABELH    5
#define MACH_PORT_RIGHT_NUMBER    6

#define MACH_PORT_TYPE_SEND      (1u << (MACH_PORT_RIGHT_SEND + 16))
#define MACH_PORT_TYPE_RECEIVE   (1u << (MACH_PORT_RIGHT_RECEIVE + 16))
#define MACH_PORT_TYPE_SEND_ONCE (1u << (MACH_PORT_RIGHT_SEND_ONCE + 16))
#define MACH_PORT_TYPE_PORT_SET  (1u << (MACH_PORT_RIGHT_PORT_SET + 16))
#define MACH_PORT_TYPE_DEAD_NAME (1u << (MACH_PORT_RIGHT_DEAD_NAME + 16))

#define MACH_PORT_QLIMIT_ZERO    0
#define MACH_PORT_QLIMIT_BASIC   5
#define MACH_PORT_QLIMIT_SMALL   16
#define MACH_PORT_QLIMIT_LARGE   1024
#define MACH_PORT_QLIMIT_MAX     1024

typedef struct mach_port_limits {
	mach_port_msgcount_t mpl_qlimit;
} mach_port_limits_t;

typedef struct mach_port_options {
	uint32_t flags;
	mach_port_limits_t mpl;
	uint64_t reserved[2];
} mach_port_options_t;

#define MPO_CONTEXT_AS_GUARD 0x01
#define MPO_QLIMIT           0x02
#define MPO_TEMPOWNER        0x04
#define MPO_IMPORTANCE_RECEIVER 0x08
#define MPO_INSERT_SEND_RIGHT 0x10
#define MPO_STRICT           0x20
#define MPO_DENAP_RECEIVER   0x40
#define MPO_IMMOVABLE_RECEIVE 0x80

#endif
