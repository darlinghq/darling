/* SPDX-License-Identifier: GPL-3.0-only */
/* VM protection bits beyond the three std_types.h defines, from the public Mach names and values. */
#ifndef LS_MACH_VM_PROT_H
#define LS_MACH_VM_PROT_H
#include <mach/std_types.h>
#ifndef VM_PROT_DEFAULT
#define VM_PROT_DEFAULT (VM_PROT_READ | VM_PROT_WRITE)
#endif
#ifndef VM_PROT_COPY
#define VM_PROT_COPY 0x10
#endif
#ifndef VM_PROT_IS_MASK
#define VM_PROT_IS_MASK 0x40
#endif
#endif
