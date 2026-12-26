/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach kern_return.h for the private libSystem, written clean-room from public Mach return codes. */
#ifndef LS_MACH_KERN_RETURN_H
#define LS_MACH_KERN_RETURN_H

typedef int kern_return_t;

#define KERN_SUCCESS            0
#define KERN_INVALID_ADDRESS    1
#define KERN_PROTECTION_FAILURE 2
#define KERN_NO_SPACE           3
#define KERN_INVALID_ARGUMENT   4
#define KERN_FAILURE            5
#define KERN_RESOURCE_SHORTAGE  6
#define KERN_NOT_RECEIVER       7
#define KERN_NO_ACCESS          8
#define KERN_MEMORY_FAILURE     9
#define KERN_MEMORY_ERROR       10
#define KERN_ALREADY_IN_SET     11
#define KERN_NOT_IN_SET         12
#define KERN_NAME_EXISTS        13
#define KERN_ABORTED            14
#define KERN_INVALID_NAME       15
#define KERN_INVALID_TASK       16
#define KERN_INVALID_RIGHT      17
#define KERN_INVALID_VALUE      18
#define KERN_UREFS_OVERFLOW     19
#define KERN_INVALID_CAPABILITY 20
#define KERN_RIGHT_EXISTS       21
#define KERN_INVALID_HOST       22
#define KERN_MEMORY_PRESENT     23
#define KERN_INVALID_OBJECT     29
#define KERN_TERMINATED         37
#define KERN_NOT_SUPPORTED      46
#define KERN_OPERATION_TIMED_OUT 49
#define KERN_RETURN_MAX         0x100

#endif
