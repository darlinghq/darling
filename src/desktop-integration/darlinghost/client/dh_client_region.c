// SPDX-License-Identifier: GPL-3.0-only
// dh_client_region: see dh_client_region.h.
#include "dh_client_region.h"
#include <mach/mach_vm.h>

int32_t dh_cregion_map(mach_port_t entry, uint32_t size, uint32_t prot, uint64_t *addr)
{
	mach_vm_address_t a = 0;
	memory_object_size_t got = size, extra = 1;
	mach_port_t sub = MACH_PORT_NULL;
	vm_prot_t p = VM_PROT_READ | (prot & DH_MAP_WRITE ? VM_PROT_WRITE : 0);
	if (!addr || !MACH_PORT_VALID(entry) || !size || size % (16u << 10) || !(prot & DH_MAP_READ) || (prot & ~(DH_MAP_READ | DH_MAP_WRITE))) return DH_E_INVAL;
	// Refuse MAP_MEM_VM_SHARE copy entries and mismatched sizes before mapping: published XNU osfmk/vm/vm_map.c (vm_map_enter_mem_object, is_copy)
	// maps them whole from offset 0, and osfmk/vm/vm_user.c (mach_make_memory_entry_internal) rejects is_copy parents and out-of-bounds offsets.
	if (mach_make_memory_entry_64(mach_task_self(), &got, 0, p, &sub, entry)) return DH_E_PROVIDER;
	mach_port_deallocate(mach_task_self(), sub);
	if (got != size) return DH_E_PROVIDER;
	sub = MACH_PORT_NULL;
	// extra = 1 rounds up to one host page (4 KiB on x86_64, 16 KiB on arm64), catching any extra page beyond size.
	if (!mach_make_memory_entry_64(mach_task_self(), &extra, size, p, &sub, entry)) { mach_port_deallocate(mach_task_self(), sub); return DH_E_PROVIDER; }
	// max = cur: no later upgrade.
	if (mach_vm_map(mach_task_self(), &a, size, 0, VM_FLAGS_ANYWHERE, entry, 0, FALSE, p, p, VM_INHERIT_NONE)) return DH_E_PROVIDER;
	*addr = a;
	return DH_OK;
}

void dh_cregion_unmap(uint64_t addr, uint32_t size) { if (addr && size) mach_vm_deallocate(mach_task_self(), addr, size); }
void dh_cregion_release(mach_port_t entry) { if (MACH_PORT_VALID(entry)) mach_port_deallocate(mach_task_self(), entry); }
