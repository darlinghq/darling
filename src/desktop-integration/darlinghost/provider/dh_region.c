// SPDX-License-Identifier: GPL-3.0-only
// dh_region: see dh_region.h.
#include "dh_region.h"
#include <mach/mach_vm.h>

#define TASK mach_task_self()

uint32_t dh_region_round(uint64_t bytes)
{
	if (!bytes || bytes > DH_REGION_MAX) return 0; // also rules out a wrap in the sum below
	return (uint32_t)((bytes + DH_REGION_UNIT - 1) / DH_REGION_UNIT * DH_REGION_UNIT);
}

int32_t dh_region_create(dh_region *r, uint64_t bytes)
{
	uint32_t n = dh_region_round(bytes);
	memory_object_size_t got = n;
	mach_vm_address_t a = 0;
	mach_port_t e = MACH_PORT_NULL;
	*r = (dh_region){ 0 };
	if (!n) return DH_E_INVAL;
	if (mach_make_memory_entry_64(TASK, &got, 0, MAP_MEM_NAMED_CREATE | VM_PROT_READ | VM_PROT_WRITE, &e, MACH_PORT_NULL)) return DH_E_PROVIDER;
	if (got != n || mach_vm_map(TASK, &a, n, 0, VM_FLAGS_ANYWHERE, e, 0, FALSE, VM_PROT_READ | VM_PROT_WRITE, VM_PROT_READ | VM_PROT_WRITE, VM_INHERIT_NONE)) {
		mach_port_deallocate(TASK, e);
		return DH_E_PROVIDER;
	}
	*r = (dh_region){ e, (void *)(uintptr_t)a, n };
	return DH_OK;
}

int32_t dh_region_sub_readonly(const dh_region *r, uint32_t off, uint32_t n, mach_port_t *ro)
{
	memory_object_size_t got = n;
	*ro = MACH_PORT_NULL;
	if (!r->entry || !n || off % DH_REGION_UNIT || n % DH_REGION_UNIT || off > r->size || n > r->size - off) return DH_E_INVAL;
	if (mach_make_memory_entry_64(TASK, &got, off, VM_PROT_READ, ro, r->entry)) { *ro = MACH_PORT_NULL; return DH_E_PROVIDER; }
	if (got != n) { mach_port_deallocate(TASK, *ro); *ro = MACH_PORT_NULL; return DH_E_PROVIDER; }
	return DH_OK;
}

void dh_region_destroy(dh_region *r)
{
	if (r->addr) mach_vm_deallocate(TASK, (mach_vm_address_t)(uintptr_t)r->addr, r->size);
	if (r->entry) mach_port_deallocate(TASK, r->entry);
	*r = (dh_region){ 0 };
}
