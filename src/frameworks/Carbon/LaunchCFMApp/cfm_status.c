/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_status.h"

#include <stdio.h>

const char *cfm_status_string(enum cfm_status status)
{
	switch (status) {
	case CFM_OK: return "ok";
	case CFM_ERR_ALIGNMENT: return "alignment";
	case CFM_ERR_TOO_BIG: return "too-big";
	case CFM_ERR_MAP: return "map";
	case CFM_ERR_ADDRESS: return "address";
	case CFM_ERR_PROTECT: return "protect";
	}
	return "unknown";
}

int cfm_error_message(const struct cfm_error *e, char *buf, size_t cap)
{
	switch (e->status) {
	case CFM_ERR_ALIGNMENT:
		return snprintf(buf, cap, "section %u asks for 2^%llu alignment, more than a page",
			(unsigned)e->section, (unsigned long long)e->value);
	case CFM_ERR_TOO_BIG:
		return snprintf(buf, cap, "section %u needs %llu bytes of pages, which cannot fit the 32-bit guest",
			(unsigned)e->section, (unsigned long long)e->value);
	case CFM_ERR_MAP:
		return snprintf(buf, cap, "cannot map %llu bytes for section %u", (unsigned long long)e->value,
			(unsigned)e->section);
	case CFM_ERR_ADDRESS:
		return snprintf(buf, cap, "section %u was mapped at 0x%llx, unaligned or not wholly below 4 GiB",
			(unsigned)e->section, (unsigned long long)e->value);
	case CFM_ERR_PROTECT:
		return snprintf(buf, cap, "cannot set the protection of section %u", (unsigned)e->section);
	default:
		break;
	}
	return snprintf(buf, cap, "%s", cfm_status_string(e->status));
}
