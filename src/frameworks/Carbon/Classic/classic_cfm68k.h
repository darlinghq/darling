/* SPDX-License-Identifier: GPL-3.0-only */
/* The resources of a CFM-68K application: cfrg 0 names an 'rseg' resource (the descriptor, rseg 0), which names a second
   'rseg' resource holding the PEF container of the application. Mac OS Runtime Architectures chapter 1 (Listings 1-2, 1-3)
   and chapter 9 (Figures 9-5, 9-10); our reading is src/libpef/CFM68K.md rows CG7 to CG9. Pure: it reads bytes only. */
#ifndef CLASSIC_CFM68K_H
#define CLASSIC_CFM68K_H

#include "classic_internal.h"

#define CLASSIC_RES_RSEG CLASSIC_FOURCC('r', 's', 'e', 'g')

struct classic_cfm68k_rseg {
	const uint8_t *container;   /* the secondary rseg resource: a PEF container, valid as long as the resource map is */
	uint32_t length;
	uint32_t below_a5;          /* rseg 0's below-A5 size (offset 0x34) */
	uint16_t last_code;         /* rseg 0's last valid CODE resource ID (offset 0x32) */
};

/* Finds the application's m68k member in cfrg 0, reads and checks its rseg 0 descriptor and fetches the container.
   Every failure is CLASSIC_ERR_RESOURCE with the resource that is wrong in the message. */
enum classic_status classic_cfm68k_find(const struct classic_res *res, struct classic_cfm68k_rseg *out, struct classic_error *err);

#endif
