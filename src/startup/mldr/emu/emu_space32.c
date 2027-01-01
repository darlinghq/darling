#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_space32.h"
#include "emu_guest_alloc32.h"
#include "../commpage.h"
#if DARLING_EMU_GUEST_PPC
#include "ppc/emu_ppc.h"
#endif
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <unistd.h>

#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif

#define MAIN_STACK_RESERVE_MAX (8UL * 1024 * 1024)

// The same size policy as the i386 build of mldr (main_stack_reserve() in mldr.c, which is private to that build
// and maps with the host's calls): the stack limit, as the main thread of a macOS process has, but at most 8 MiB.
static unsigned long main_stack_reserve(unsigned long min_size, unsigned long page)
{
	struct rlimit limit;
	unsigned long reserve = MAIN_STACK_RESERVE_MAX;
	if (getrlimit(RLIMIT_STACK, &limit) == 0 && limit.rlim_cur != RLIM_INFINITY && limit.rlim_cur < reserve)
		reserve = limit.rlim_cur;
	if (reserve < min_size)
		reserve = min_size;
	return reserve & ~(page - 1);
}

void emu_space32_setup(struct load_results* lr, unsigned long min_stack_size)
{
	const unsigned long page = (unsigned long)sysconf(_SC_PAGESIZE);
	const unsigned long reserve = main_stack_reserve(min_stack_size, page);

	// The space comes first, so that its report of the host's mappings below 4 GiB (made when it is created) does not
	// name the commpage, which is the host's own page by design.
	emu_guest32_default();
#if DARLING_EMU_COMPAT32
	// the guest's int $0x80 mmap goes to the kernel, past the allocator
	emu_guest32_set_guest_maps_directly(emu_guest32_default(), true);
#endif
#if DARLING_EMU_GUEST_PPC
	// a PowerPC process has its own commpage at 0xffff8000; its stack starts lower to keep 0xfffeff00 free for libobjc
	if (lr->emulated_ppc) {
		emu_ppc_commpage_setup();
		lr->stack_top = PPC_MAIN_STACK_TOP;
	}
	else
#endif
	{
		commpage_setup_arch(false, true);
		lr->stack_top = commpage_address_arch(false, true);
	}

	const int flags = MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE;
	void* stack = emu_guest32_host_mmap((void*)(lr->stack_top - reserve), reserve, PROT_READ | PROT_WRITE,
		flags | MAP_FIXED_NOREPLACE, -1, 0);
	if (stack == MAP_FAILED && errno == EEXIST) {
		stack = emu_guest32_host_mmap(NULL, reserve, PROT_READ | PROT_WRITE, flags, -1, 0);
		if (stack != MAP_FAILED)
			lr->stack_top = (unsigned long)stack + reserve;
	}
	if (stack == MAP_FAILED || mprotect(stack, page, PROT_NONE) != 0) {
		fprintf(stderr, "Failed to allocate the main thread stack of an i386 guest: %d (%s)\n", errno, strerror(errno));
		exit(1);
	}
	lr->stack_map_size = reserve - page;
}
