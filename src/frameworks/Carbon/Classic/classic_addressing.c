/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Sources: Inside Macintosh: Memory, "Address Mode"; Inside Macintosh: Macintosh Toolbox Essentials, "The Size Resource". See
   classic_addressing.h. */
#include "classic_addressing.h"

#include <string.h>

#include "classic_internal.h"

enum classic_status classic_addressing_choose(enum classic_model model, int has_size, uint16_t size_flags, const char *override,
	int *addr24, struct classic_error *err)
{
	int forced = 0;

	if (override) {
		if (!strcmp(override, "24"))
			forced = 24;
		else if (!strcmp(override, "32"))
			forced = 32;
		else
			return classic_fail(err, CLASSIC_ERR_ARG, "%s=\"%.40s\" is not an addressing mode: use 24 or 32", CLASSIC_ADDRESSING_ENV,
				override);
	}
	if (model < CLASSIC_MODEL_68020) {
		if (forced == 32)
			return classic_fail(err, CLASSIC_ERR_ARG, "%s=32 asks a 68000 or 68010, which have 24 address lines, for 32-bit addressing",
				CLASSIC_ADDRESSING_ENV);
		*addr24 = 1;
	} else if (forced) {
		*addr24 = forced == 24;
	} else {
		*addr24 = !has_size || !(size_flags & CLASSIC_SIZE_32BIT_COMPATIBLE);
	}
	return CLASSIC_OK;
}
