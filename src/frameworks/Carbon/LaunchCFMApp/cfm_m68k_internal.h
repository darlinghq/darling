/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CFM_M68K_INTERNAL_H
#define CFM_M68K_INTERNAL_H

#include "cfm_m68k.h"

#define CFM_M68K_PIECE 0x10000u
#define CFM_M68K_MAX_IMPORT_STUBS ((size_t)(CFM_M68K_PIECE / 2u - CFM_M68K_FIRST_NATIVE))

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
