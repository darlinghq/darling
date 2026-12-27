/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Sources: Inside Macintosh: Memory, "Address Mode"; Inside Macintosh: Macintosh Toolbox Essentials, "The Size Resource". See
   classic_addressing.h. */
#include "classic_addressing.h"

#include <string.h>

#include "classic_be.h"
#include "classic_internal.h"

#define PEF_HEADER_TAGS "Joy!peffpwpc"
#define PEF_HEADER_TAGS_LENGTH 12
#define PEF_HEADER_LENGTH 40  /* the container header (RT Table 8-1); its format version, 1, is the long after the tags */

int classic_addressing_carries_powerpc(const uint8_t *data, size_t length)
{
	size_t at = 0;
	const uint8_t *p;

	while (data != NULL && length - at >= PEF_HEADER_LENGTH
		&& (p = memchr(data + at, 'J', length - at - PEF_HEADER_LENGTH + 1)) != NULL) {
		at = (size_t)(p - data);
		if (memcmp(p, PEF_HEADER_TAGS, PEF_HEADER_TAGS_LENGTH) == 0 && classic_get32(p + PEF_HEADER_TAGS_LENGTH) == 1)
			return 1;
		at++;
	}
	return 0;
}

enum classic_status classic_addressing_choose(enum classic_model model, int has_size, uint16_t size_flags, int powerpc, const char *override,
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
	} else if (powerpc) {
		/* QUIRK: an application whose file carries PowerPC code (a PowerPC container in its data fork, classic_addressing_carries_powerpc)
		   runs with 32-bit addressing whatever its SIZE resource says. A PowerPC
		   Macintosh has no 24-bit mode (Inside Macintosh: PowerPC System Software, chapter 1: 68k code is emulated with 32-bit
		   addressing), so such an application can only have run its PowerPC part with 32-bit addressing, and a 24-bit program cannot
		   load PowerPC code here (cfragArchitectureErr, GUESS C157). Evidence: inference (tier 5) from that chapter, GUESS A2; the
		   property of the file, never of a particular application. Test: check_addressing.c ("carries PowerPC code") and the mmppc1
		   fixture's ppcfile variant. */
		*addr24 = 0;
	} else {
		*addr24 = !has_size || !(size_flags & CLASSIC_SIZE_32BIT_COMPATIBLE);
	}
	return CLASSIC_OK;
}
