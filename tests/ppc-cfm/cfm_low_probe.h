/* SPDX-License-Identifier: GPL-3.0-only */
/* Probes low-4 GiB mmap directly so host tests skip only when the OS forbids it, not on cfm_host_posix regressions. */
#ifndef CFM_LOW_PROBE_H
#define CFM_LOW_PROBE_H

#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>

#include "cfm_host.h"

#ifdef __APPLE__
#include <mach/mach.h>
#endif

static inline int cfm_test_probe_low_space(uintptr_t hint)
{
	void *m = mmap((void *)hint, CFM_PAGE_SIZE, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
	int ok = m == (void *)hint;

	if (m != MAP_FAILED)
		munmap(m, CFM_PAGE_SIZE);
	return ok;
}

static inline int cfm_test_has_low_space(uintptr_t hint)
{
	int ok = cfm_test_probe_low_space(hint);

	if (!ok)
		printf("SKIP: no low addresses to map the guest at\n");
	return ok;
}

#ifdef __APPLE__
/* Region permissions covering address ("r--p", "r-xp", "rw-p", "rwxp"), or "" if unmapped or PROT_NONE. */
static inline const char *cfm_test_region_perms(uintptr_t address, char out[8])
{
	vm_address_t reg = (vm_address_t)address;
	vm_size_t sz = 0;
	vm_region_basic_info_data_64_t info;
	mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
	mach_port_t obj = MACH_PORT_NULL;

	out[0] = 0;
	if (vm_region_64(mach_task_self(), &reg, &sz, VM_REGION_BASIC_INFO_64,
		(vm_region_info_t)&info, &count, &obj) != KERN_SUCCESS)
		return out;
	if (obj != MACH_PORT_NULL)
		mach_port_deallocate(mach_task_self(), obj);
	if (reg <= (vm_address_t)address && (vm_address_t)address - reg < sz) {
		vm_prot_t rwx = info.protection & (VM_PROT_READ | VM_PROT_WRITE | VM_PROT_EXECUTE);

		if (rwx != VM_PROT_NONE)
			snprintf(out, 8, "%c%c%cp",
				(rwx & VM_PROT_READ) ? 'r' : '-',
				(rwx & VM_PROT_WRITE) ? 'w' : '-',
				(rwx & VM_PROT_EXECUTE) ? 'x' : '-');
	}
	return out;
}

/* True iff address lies inside an existing VM region whose r/w/x permissions are all clear (PROT_NONE). */
static inline int cfm_test_region_prot_none(uintptr_t address)
{
	vm_address_t reg = (vm_address_t)address;
	vm_size_t sz = 0;
	vm_region_basic_info_data_64_t info;
	mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
	mach_port_t obj = MACH_PORT_NULL;

	if (vm_region_64(mach_task_self(), &reg, &sz, VM_REGION_BASIC_INFO_64,
		(vm_region_info_t)&info, &count, &obj) != KERN_SUCCESS)
		return 0;
	if (obj != MACH_PORT_NULL)
		mach_port_deallocate(mach_task_self(), obj);
	return reg <= (vm_address_t)address && (vm_address_t)address - reg < sz
		&& (info.protection & (VM_PROT_READ | VM_PROT_WRITE | VM_PROT_EXECUTE)) == VM_PROT_NONE;
}
#endif

#endif
