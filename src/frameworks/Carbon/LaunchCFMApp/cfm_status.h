/* SPDX-License-Identifier: GPL-3.0-only */
/* What can go wrong in the host-testable core of LaunchCFMApp, and the sentence for each. Plain C on
   uint32 guest addresses: it builds for the host (ctest) and for the PowerPC guest alike. */
#ifndef CFM_STATUS_H
#define CFM_STATUS_H

#include <stddef.h>
#include <stdint.h>

#include <pef/pef.h>

enum cfm_status {
	CFM_OK = 0,
	CFM_ERR_ALIGNMENT,  /* a section asks for more alignment than a page (GUESS L7) */
	CFM_ERR_TOO_BIG,    /* a section's pages cannot fit the 32-bit guest */
	CFM_ERR_MAP,        /* the host could not map a region */
	CFM_ERR_ADDRESS,    /* the host mapped a region that is unaligned or not wholly below 4 GiB */
	CFM_ERR_PROTECT,    /* the host could not set a region's protection */
};

/* section is the section the failure is about, value the number that the message quotes (the alignment
   exponent, or the page-rounded length). */
struct cfm_error {
	enum cfm_status status;
	uint32_t section;
	uint64_t value;
};

const char *cfm_status_string(enum cfm_status status);

/* Writes the one-line message for e into buf (at most cap bytes, NUL included) and returns its length
   as snprintf does. */
int cfm_error_message(const struct cfm_error *e, char *buf, size_t cap);

#endif
