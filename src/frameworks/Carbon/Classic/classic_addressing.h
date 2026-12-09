/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The addressing mode a 68K application runs in: 24-bit, where the CPU ignores the high byte of an address (the Memory Manager keeps
   its flags there) and all the application can reach is below 16 MiB, or 32-bit.

   On a real Macintosh the mode was a property of the machine (Inside Macintosh: Memory, "Address Mode"; the Memory control panel of
   System 7 switched it for all applications, and 24-bit mode was the only one before the Mac II). The classic layer picks it per
   application, by this rule (GUESS A1), so that an application written for 24-bit addressing runs as it was written and a 32-bit
   clean one is not limited:

     - a 68000 or 68010 model is 24-bit (those CPUs have 24 address lines), whatever else is said;
     - otherwise the application's SIZE resource decides (Macintosh Toolbox Essentials, "The Size Resource"): 24-bit if it lacks the
       is32BitCompatible flag, or if the application has no SIZE resource at all, 32-bit if it has the flag;
     - DARLING_M68K_ADDRESSING=24 or 32 overrides the rule on a 68020 or later model, in both directions.

   Mixed Mode 68K code inside a PowerPC application and every PowerPC application are always 32-bit (their memory is Darling's). */
#ifndef CLASSIC_ADDRESSING_H
#define CLASSIC_ADDRESSING_H

#include <stdint.h>

#include "classic_image.h"

#define CLASSIC_ADDRESSING_ENV "DARLING_M68K_ADDRESSING"

/* The SIZE resource's is32BitCompatible flag (Toolbox Essentials, p. 2-116) */
#define CLASSIC_SIZE_32BIT_COMPATIBLE 0x0080u

/* override is the value of the environment variable (NULL if unset): "24" or "32"; anything else, an empty value included, is refused.
   *addr24 is 1 for 24-bit addressing. CLASSIC_ERR_ARG with a message if the override is not valid or asks a 68000 or 68010 for 32 bits. */
enum classic_status classic_addressing_choose(enum classic_model model, int has_size, uint16_t size_flags, const char *override,
	int *addr24, struct classic_error *err);

#endif
