/* SPDX-License-Identifier: GPL-3.0-only */
/* Probes low-4 GiB mmap directly so host tests skip only when the OS forbids it, not on cfm_host_posix regressions. */
#ifndef CFM_LOW_PROBE_H
#define CFM_LOW_PROBE_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "cfm_host_posix.h"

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

/* Whether a test that can have its guest at host addresses is asked to use a window where that is possible too */
static inline int cfm_test_window_asked(void)
{
	const char *w = getenv("CLASSIC_TEST_WINDOW");

	return w != NULL && strcmp(w, "1") == 0;
}

/* The exit status of a test that gets no window: a failure, as it asks for one only where it is told to or has no low address to run at */
static inline int cfm_test_window_refused(void)
{
	printf("FAIL: no guest window to map the guest in\n");
	return 1;
}

/* cfm_posix_init_window with the 4 GiB that the 68k engine needs, at a host address that is no multiple of 4 GiB: at a multiple, a host
   address cut to 32 bits is the guest address, and code that converts it so by mistake would pass. macOS likes to give one: other
   windows then hold them while p's is opened again. p's is the last one opened, as the termination routines go to that one. */
static inline int cfm_test_engine_window_calling(struct cfm_posix *p, uint32_t hint,
	uint32_t (*call)(uint32_t tvect, uint32_t arg), struct cfm_host *out)
{
	const uint64_t size = (uint64_t)1 << 32;
	struct cfm_posix held[4];
	struct cfm_host unused;
	unsigned n = 0;
	int ok = cfm_posix_init_window(p, size, hint, call, out);

	/* the address after it can be a multiple too, once the program has opened many windows */
	while (ok && (uint32_t)p->guest_base == 0) {
		cfm_posix_destroy_window(p);
		ok = n < sizeof held / sizeof held[0] && cfm_posix_init_window(&held[n], size, hint, NULL, &unused);
		if (ok) {
			n++;
			ok = cfm_posix_init_window(p, size, hint, call, out);
		}
	}
	while (n > 0)
		cfm_posix_destroy_window(&held[--n]);
	return ok;
}

static inline int cfm_test_engine_window(struct cfm_posix *p, uint32_t hint, struct cfm_host *out)
{
	return cfm_test_engine_window_calling(p, hint, NULL, out);
}

/* length bytes of guest memory from the guest address at, for a test that needs no more than that: *host is their host address and *base
   that of guest address 0, NULL where the two are the same. 0, or the exit status of a failed test after a message. */
static inline int cfm_test_guest_memory(struct cfm_posix *p, struct cfm_host *h, uint32_t at, uint32_t length, uint8_t **host, uint8_t **base)
{
	uint32_t address;

	if (!cfm_test_window_asked() && cfm_test_probe_low_space(at))
		cfm_posix_init(p, at, NULL, h);
	else if (!cfm_test_engine_window(p, at, h))
		return cfm_test_window_refused();
	*base = (uint8_t *)h->guest_base;
	if (h->map(h->ctx, length, host, &address) && address == at)
		return 0;
	printf("FAIL: the guest memory at 0x%08x is not mapped\n", (unsigned)at);
	return 1;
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
