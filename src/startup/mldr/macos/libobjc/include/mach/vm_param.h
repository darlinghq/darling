/* SPDX-License-Identifier: GPL-3.0-only */
/* The private libSystem's mach/vm_param.h plus the address-space bounds objc4 reads. The values are the macOS arm64 ABI's, written
 * as numbers: a guest never asks the host for them. */
#ifndef LS_OBJC_MACH_VM_PARAM_H
#define LS_OBJC_MACH_VM_PARAM_H
#include_next <mach/vm_param.h>
#ifndef MACH_VM_MAX_ADDRESS
#define MACH_VM_MAX_ADDRESS ((unsigned long long)0x00007FFFFE000000ULL)
#endif
#ifndef PAGE_MAX_SHIFT
#define PAGE_MAX_SHIFT 14
#define PAGE_MAX_SIZE (1 << PAGE_MAX_SHIFT)
#define PAGE_MIN_SHIFT 12
#define PAGE_MIN_SIZE (1 << PAGE_MIN_SHIFT)
#endif
#ifndef VM_MAKE_TAG
#define VM_MAKE_TAG(tag) ((tag) << 24)
#endif
#define VM_MEMORY_FOUNDATION 30
#ifndef VM_FLAGS_ANYWHERE
#define VM_FLAGS_ANYWHERE 0x0001
#endif
#endif
