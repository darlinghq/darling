/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Darwin mach/vm_param.h for the private libSystem, written clean-room from architecture page sizes. */
#ifndef LS_MACH_VM_PARAM_H
#define LS_MACH_VM_PARAM_H

#if defined(__arm64__) || defined(__aarch64__)
#define PAGE_SHIFT 14
#define PAGE_SIZE  16384
#else
#define PAGE_SHIFT 12
#define PAGE_SIZE  4096
#endif
#define PAGE_MASK (PAGE_SIZE - 1)

#ifndef __ASSEMBLER__
extern unsigned long vm_page_size;
#endif

#endif
