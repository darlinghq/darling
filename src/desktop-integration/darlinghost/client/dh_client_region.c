// SPDX-License-Identifier: GPL-3.0-only
// dh_client_region: see dh_client_region.h.
#include "dh_client_region.h"
#include <mach/mach_vm.h>

int32_t dh_cregion_map(mach_port_t entry, uint32_t size, uint32_t prot, uint64_t *addr)
{
	mach_vm_address_t a = 0;
	vm_prot_t p = VM_PROT_READ | (prot & DH_MAP_WRITE ? VM_PROT_WRITE : 0);
	if (!addr || !MACH_PORT_VALID(entry) || !size || size % (16u << 10) || !(prot & DH_MAP_READ) || (prot & ~(DH_MAP_READ | DH_MAP_WRITE))) return DH_E_INVAL;
	// The kernel refuses an entry shorter than size, and protection above what the entry allows. max = cur: no later upgrade.
	if (mach_vm_map(mach_task_self(), &a, size, 0, VM_FLAGS_ANYWHERE, entry, 0, FALSE, p, p, VM_INHERIT_NONE)) return DH_E_PROVIDER;
	*addr = a;
	return DH_OK;
}

void dh_cregion_unmap(uint64_t addr, uint32_t size) { if (addr && size) mach_vm_deallocate(mach_task_self(), addr, size); }
void dh_cregion_release(mach_port_t entry) { if (MACH_PORT_VALID(entry)) mach_port_deallocate(mach_task_self(), entry); }
