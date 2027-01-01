/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CFM_M68K_INTERNAL_H
#define CFM_M68K_INTERNAL_H

#include "cfm_m68k.h"

#define CFM_M68K_PIECE 0x10000u

/* What the host that maps the region needs of it: its address and its length are multiples of this. Where the guest's memory is
   the host's (a posix host, the engine in the process) nothing is needed, and 1 keeps the region as it was; the bridged engine
   (cfm_m68k_stub.c) pins the register block and low memory page by page of the HOST, whose page is up to 16 KiB and not the
   guest's 4 KiB (CFM_PAGE_SIZE), so that a build for it defines this as that (the host's largest page), and the register block,
   the one piece of 4 KiB at the end, is rounded up to it. Never the guest's own sysconf: it is the guest's page. */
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
