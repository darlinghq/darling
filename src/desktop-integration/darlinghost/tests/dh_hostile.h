// SPDX-License-Identifier: GPL-3.0-only
// The hostile guest's part of a test: what a guest that holds a writable entry can do to the provider. Test code only: never part of the
// provider, the client library or an installed file. The two calls: change the cache mode of an entry the guest holds (0 if it worked, else the kernel's refusal), and make a port of a kernel object kind.
#ifndef DH_HOSTILE_H
#define DH_HOSTILE_H
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach/memory_object_types.h>
#include <unistd.h>

enum { DH_HOSTILE_SIGBUS = 2, DH_HOSTILE_SIGILL = 4 }; // cache modes (MAP_MEM_IO, MAP_MEM_WCOMB): SIGBUS on an unaligned access, SIGILL on an atomic add

// Changes the cache mode of the memory behind an entry this process holds (MAP_MEM_ONLY, mode 1 to 7), then maps it once. via_mapping: through
// a new entry made from this process's own mapping. Asks with read and write first, then with read only: 0 if either one worked, else the
// kern_return_t of the read-only try (17, KERN_INVALID_RIGHT, on a read-only entry: the mode change itself is refused).
static inline int dh_hostile_cache(mach_port_t entry, uint64_t size, unsigned mode, int via_mapping)
{
	kern_return_t k = KERN_FAILURE;
	for (int prot = 3; prot >= 1; prot -= 2) {
		mach_port_t e = entry, y = MACH_PORT_NULL;
		memory_object_size_t z = size;
		mach_vm_address_t a = 0;
		if (via_mapping) {
			if (mach_vm_map(mach_task_self(), &a, size, 0, VM_FLAGS_ANYWHERE, entry, 0, 0, prot, prot, VM_INHERIT_NONE)) continue;
			if (mach_make_memory_entry_64(mach_task_self(), &z, a, prot, &e, 0)) continue;
		}
		z = size;
		k = mach_make_memory_entry_64(mach_task_self(), &z, 0, (int)((mode << 24) | MAP_MEM_ONLY | (unsigned)prot), &y, e);
		if (!k) { mach_vm_address_t m = 0; mach_vm_map(mach_task_self(), &m, size, 0, VM_FLAGS_ANYWHERE, e, 0, 0, prot, prot, VM_INHERIT_NONE); return 0; }
	}
	return k;
}

// A send right to a kernel object of that kind, MACH_PORT_NULL if this process cannot make one.
enum { DH_HOSTILE_ENTRY, DH_HOSTILE_SEMAPHORE, DH_HOSTILE_HOST, DH_HOSTILE_TASK_NAME, DH_HOSTILE_CLOCK, DH_HOSTILE_KINDS };
static inline mach_port_t dh_hostile_port(int kind)
{
	mach_port_t p = MACH_PORT_NULL;
	memory_object_size_t z = 16u << 10;
	switch (kind) {
	case DH_HOSTILE_ENTRY: if (mach_make_memory_entry_64(mach_task_self(), &z, 0, MAP_MEM_NAMED_CREATE | 3, &p, 0)) p = MACH_PORT_NULL; break;
	case DH_HOSTILE_SEMAPHORE: if (semaphore_create(mach_task_self(), (semaphore_t *)&p, SYNC_POLICY_FIFO, 0)) p = MACH_PORT_NULL; break;
	case DH_HOSTILE_HOST: p = mach_host_self(); break;
	case DH_HOSTILE_TASK_NAME: if (task_name_for_pid(mach_task_self(), getpid(), &p)) p = MACH_PORT_NULL; break;
	case DH_HOSTILE_CLOCK: if (host_get_clock_service(mach_host_self(), SYSTEM_CLOCK, (clock_serv_t *)&p)) p = MACH_PORT_NULL; break;
	}
	return p;
}
#endif
