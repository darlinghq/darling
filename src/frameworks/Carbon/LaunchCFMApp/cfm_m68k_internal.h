/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CFM_M68K_INTERNAL_H
#define CFM_M68K_INTERNAL_H

#include "cfm_m68k.h"

#define CFM_M68K_PIECE 0x10000u

/* What the host that runs the engine needs of the region (the register block, low memory and stubs): its address and its length are
   multiples of this. Where the guest's memory is the host's (a posix host, the engine in the process) nothing is needed, and 1 keeps
   the region as it was. The bridged engine (cfm_m68k_stub.c) pins the register block and low memory page by page of the HOST, up to
   16 KiB, while the guest's page (CFM_PAGE_SIZE) is 4 KiB and its mmap gives 4 KiB pieces at any multiple of that (core's guest_sys.c,
   ppcg_host's guest_mmap): a build for it defines this as the host's largest page (0x4000, from one variable in CMake). The open
   then asks host->map for CFM_M68K_REGION_ALIGN - CFM_PAGE_SIZE bytes more, takes the first aligned address inside the map as the
   region, and gives the whole map back at the end. The register block, the one 4 KiB piece at the end, is rounded up to it. Never
   the guest's own sysconf: it is the guest's page. */
#ifndef CFM_M68K_REGION_ALIGN
#define CFM_M68K_REGION_ALIGN 1u
#endif

struct cfm_m68k_marshal_view {
	struct cfm_m68k_import_desc imp;
	struct cfm_m68k_slot_desc slots[CFM_M68K_MAX_ARGS];
};

struct cfm_m68k_stub_entry {
	uint32_t stub_index;
	uint32_t target;
	const struct cfm_bridge_routine *routine;
	char *library;
	char *symbol;
	struct cfm_m68k_marshal_view marshal;
};

const struct cfm_m68k_stub_entry *cfm_m68k_find_stub(const struct cfm_m68k *m, uint32_t stub_id);
void cfm_m68k_free_stubs(struct cfm_m68k *m);

#endif
