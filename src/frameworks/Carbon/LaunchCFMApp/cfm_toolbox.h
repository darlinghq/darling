/* SPDX-License-Identifier: GPL-3.0-only */
/* Classic Toolbox calls that Carbon replaced, as bridge routines (cfm_bridge.h): each maps onto the Carbon routine
   that took its place, which a guest runs as Mach-O code, and keeps the semantics of the Inside Macintosh volume
   for the classic call. The routine's arguments are the guest's own values (menus, ports, pointers into guest
   memory), so nothing is converted except where a classic record and its Carbon counterpart differ.

   The host supplies the way to reach Carbon (struct cfm_toolbox_source); a test supplies a fake. */
#ifndef CFM_TOOLBOX_H
#define CFM_TOOLBOX_H

#include <stdint.h>

struct cfm_bridge_env;

struct cfm_toolbox_source {
	void *ctx;
	/* The guest address of Darling's Carbon routine called name (its C name, with no leading underscore), for the
	   env's call (cfm_bridge.h). Nonzero if Carbon has it. */
	int (*carbon)(void *ctx, const char *name, uint32_t *address);
	/* length bytes of guest memory that a routine may use until it returns: the parameter block of a Carbon call.
	   0 if there is none. The routine does not rely on their contents. The bytes must not overlap the guest's stack
	   or anything the Carbon routine uses while env->call runs it, and must not be handed out again before the routine
	   returns. */
	uint32_t (*scratch)(void *ctx, uint32_t length);
};

/* The bridge routines. All have the signature of cfm_bridge_fn; the table is in cfm_bridge.c. */
#define CFM_TOOLBOX_ROUTINE(fn) \
	const char *fn(const struct cfm_bridge_env *env, const uint32_t *args, uint32_t *result)

/* Menu Manager */
CFM_TOOLBOX_ROUTINE(cfm_tb_enable_item);
CFM_TOOLBOX_ROUTINE(cfm_tb_disable_item);
CFM_TOOLBOX_ROUTINE(cfm_tb_check_item);
CFM_TOOLBOX_ROUTINE(cfm_tb_count_mitems);

/* Window Manager */
CFM_TOOLBOX_ROUTINE(cfm_tb_inval_rect);
CFM_TOOLBOX_ROUTINE(cfm_tb_valid_rect);

/* File Manager, Standard File Package, Desk Manager */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_vrefnum);
CFM_TOOLBOX_ROUTINE(cfm_tb_open_desk_acc);
CFM_TOOLBOX_ROUTINE(cfm_tb_standard_get_file);
CFM_TOOLBOX_ROUTINE(cfm_tb_standard_put_file);

#endif
