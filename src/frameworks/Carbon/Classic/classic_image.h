/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic image builder: the guest memory a 68k Mac application starts in. Plain C11 on uint32 guest
   addresses with explicit big-endian accessors, so it builds for the host (ctest) and for the ppc guest
   alike. It decides what is in memory; the engine (libdarling-m68k) runs it and Launch68kApp wires the two.

   Sources: Inside Macintosh, Memory (Memory Manager, global variables), Processes (Segment Manager), and
   the generated tables of tools/classic-gen (Multiversal, MIT) for every address and trap number. */
#ifndef CLASSIC_IMAGE_H
#define CLASSIC_IMAGE_H

#include <stddef.h>
#include <stdint.h>

#include "classic_host.h"

/* The low-memory block the engine redirects accesses below 64 KiB to (plan section 3). */
#define CLASSIC_LOWMEM_SIZE 0x10000u

enum classic_model {
	CLASSIC_MODEL_68000 = 68000,
	CLASSIC_MODEL_68010 = 68010,
	CLASSIC_MODEL_68020 = 68020,
	CLASSIC_MODEL_68030 = 68030,
	CLASSIC_MODEL_68040 = 68040,
};

enum classic_status {
	CLASSIC_OK = 0,
	CLASSIC_ERR_ARG,      /* a bad option: an application name over 31 characters, an unknown model */
	CLASSIC_ERR_HOST,     /* the host could not map a region, or mapped one that is unaligned or above 4 GiB */
	CLASSIC_ERR_TABLE,    /* the generated tables lack an entry the builder needs, or disagree on its size */
};

#define CLASSIC_ERROR_MESSAGE 200

/* message is a sentence ready to print; it is empty for CLASSIC_OK. */
struct classic_error {
	enum classic_status status;
	char message[CLASSIC_ERROR_MESSAGE];
};

struct classic_options {
	enum classic_model model;
	/* The file name as Mac OS Roman bytes, at most 31 of them: CurApName. The caller converts from the host's
	   encoding (Launch68kApp); the builder counts bytes and guesses nothing. */
	const char *app_name;
	int16_t refnum;        /* the application's resource file reference number: CurApRefNum */
};

struct classic_region {
	uint8_t *host;
	uint32_t address, length;
};

struct classic_image {
	struct classic_region lowmem;  /* address is where the host put the block, not 0 */
	uint64_t address_limit;        /* the end no region may pass: 16 MiB for a 68000 or 68010, else 4 GiB */
	uint32_t a5, stack_base, appl_limit, jt_offset, identity;  /* what the low-memory globals are set from */
};

/* Builds the image. out is zeroed first; on failure it holds whatever was mapped (the caller exits). */
enum classic_status classic_build_image(const struct classic_host *host, const struct classic_options *opt,
	struct classic_image *out, struct classic_error *err);

/* The host pointer for [address, address + length) of the guest as the 68k sees it: addresses below 64 KiB
   are the low-memory block, as in the engine. NULL if the range is not inside one region of img. */
uint8_t *classic_image_at(const struct classic_image *img, uint32_t address, uint32_t length);

#endif
