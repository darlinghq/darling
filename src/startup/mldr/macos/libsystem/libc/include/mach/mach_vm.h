/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach mach_vm.h for the private libSystem, written clean-room matching libsystem_mach.c. */
#ifndef LS_MACH_VM_H
#define LS_MACH_VM_H

#include <sys/cdefs.h>
#include <mach/mach_types.h>
#include <mach/vm_param.h>

#ifndef VM_PROT_DEFAULT
#define VM_PROT_DEFAULT (VM_PROT_READ | VM_PROT_WRITE)
#endif
#ifndef VM_PROT_IS_MASK
#define VM_PROT_IS_MASK ((vm_prot_t)0x40)
#endif
#ifndef MAP_MEM_VM_COPY
#define MAP_MEM_VM_COPY 0x200000
#endif
#ifndef VM_INHERIT_SHARE
#define VM_INHERIT_SHARE   ((vm_inherit_t)0)
#define VM_INHERIT_COPY    ((vm_inherit_t)1)
#define VM_INHERIT_NONE    ((vm_inherit_t)2)
#define VM_INHERIT_DEFAULT VM_INHERIT_COPY
#endif
#ifndef VM_MAKE_TAG
#define VM_MAKE_TAG(tag) ((int)((uint32_t)(tag) << 24))
#endif
#ifndef VM_MEMORY_LIBDISPATCH
#define VM_MEMORY_LIBDISPATCH 74
#endif
#ifndef MEMORY_OBJECT_NULL
#define MEMORY_OBJECT_NULL ((mach_port_t)0)
#endif
#ifndef mach_vm_round_page
#define mach_vm_round_page(x) (((mach_vm_offset_t)(x) + PAGE_MASK) & ~((mach_vm_offset_t)PAGE_MASK))
#endif
#ifndef _LS_MEMORY_OBJECT_TYPES_DEFINED
#define _LS_MEMORY_OBJECT_TYPES_DEFINED
typedef mach_vm_size_t memory_object_size_t;
typedef mach_vm_offset_t memory_object_offset_t;
#endif

__BEGIN_DECLS
kern_return_t mach_vm_allocate(vm_map_t target, mach_vm_address_t *address, mach_vm_size_t size, int flags);
kern_return_t mach_vm_deallocate(vm_map_t target, mach_vm_address_t address, mach_vm_size_t size);
kern_return_t mach_vm_protect(vm_map_t target, mach_vm_address_t address, mach_vm_size_t size, boolean_t set_maximum, vm_prot_t new_protection);
kern_return_t mach_vm_map(vm_map_t target_task, mach_vm_address_t *address, mach_vm_size_t size, mach_vm_offset_t mask, int flags, mem_entry_name_port_t object, memory_object_offset_t offset, boolean_t copy, vm_prot_t cur_protection, vm_prot_t max_protection, vm_inherit_t inheritance);
kern_return_t mach_vm_remap(vm_map_t target_task, mach_vm_address_t *target_address, mach_vm_size_t size, mach_vm_offset_t mask, int flags, vm_map_t src_task, mach_vm_address_t src_address, boolean_t copy, vm_prot_t *cur_protection, vm_prot_t *max_protection, vm_inherit_t inheritance);
kern_return_t mach_make_memory_entry_64(vm_map_t target_task, memory_object_size_t *size, memory_object_offset_t offset, vm_prot_t permission, mem_entry_name_port_t *object_handle, mem_entry_name_port_t parent_entry);
kern_return_t vm_allocate(vm_map_t target_task, vm_address_t *address, vm_size_t size, int flags);
kern_return_t vm_deallocate(vm_map_t target_task, vm_address_t address, vm_size_t size);
kern_return_t vm_protect(vm_map_t target_task, vm_address_t address, vm_size_t size, boolean_t set_maximum, vm_prot_t new_protection);
__END_DECLS

#endif
