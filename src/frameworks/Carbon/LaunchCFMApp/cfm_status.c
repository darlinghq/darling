/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_status.h"

#include <stdio.h>

const char *cfm_status_string(enum cfm_status status)
{
	switch (status) {
	case CFM_OK: return "ok";
	case CFM_ERR_PEF: return "pef";
	case CFM_ERR_ARCH: return "arch";
	case CFM_ERR_NOT_M68K: return "not-m68k";
	case CFM_ERR_M68K_IMPORTS: return "m68k-imports";
	case CFM_ERR_PLACEMENT: return "placement";
	case CFM_ERR_NO_MAIN: return "no-main";
	case CFM_ERR_INIT: return "init";
	case CFM_ERR_MEMORY: return "memory";
	case CFM_ERR_ALIGNMENT: return "alignment";
	case CFM_ERR_TOO_BIG: return "too-big";
	case CFM_ERR_MAP: return "map";
	case CFM_ERR_ADDRESS: return "address";
	case CFM_ERR_PROTECT: return "protect";
	}
	return "unknown";
}

int cfm_miss_message(const struct cfm_miss *m, char *buf, size_t cap)
{
	switch (m->reason) {
	case CFM_MISS_LIBRARY:
		return snprintf(buf, cap, "library \"%s\" has no Mach-O mapping", m->library);
	case CFM_MISS_LOAD:
		return snprintf(buf, cap, "image \"%s\" of library \"%s\" could not be loaded%s%s", m->image, m->library,
			m->why != NULL ? ": " : "", m->why != NULL ? m->why : "");
	case CFM_MISS_SYMBOL:
		return snprintf(buf, cap, "symbol \"%s\" not found in \"%s\" (class %u)", m->symbol, m->library,
			m->symbol_class);
	case CFM_MISS_CLASS:
		return snprintf(buf, cap, "unsupported import class %u for symbol \"%s\" in \"%s\"", m->symbol_class,
			m->symbol, m->library);
	case CFM_MISS_MEMORY:
		return snprintf(buf, cap, "no memory for the transition vector of symbol \"%s\" in \"%s\"", m->symbol,
			m->library);
	case CFM_MISS_RUNTIME:
		return snprintf(buf, cap, "could not set up the runtime for symbol \"%s\" in \"%s\"", m->symbol,
			m->library);
	case CFM_MISS_CALLBACK:
		return snprintf(buf, cap, "parameter %u of \"%s\" in \"%s\" is a procedure pointer, and nothing converts a PEF "
			"transition vector for the Mach-O function", m->param, m->symbol, m->library);
	case CFM_MISS_ADAPTER:
		return snprintf(buf, cap, "parameter %u of \"%s\" in \"%s\" is a procedure pointer, and the host cannot place the adapter "
			"that converts it", m->param, m->symbol, m->library);
	case CFM_MISS_MARSHAL:
		return snprintf(buf, cap, "no CFM-68K marshaller for symbol \"%s\" in \"%s\"", m->symbol, m->library);
	case CFM_MISS_ENGINE:
		return snprintf(buf, cap, "the 68k engine serves its native stubs through a hook, so \"%s\" in \"%s\" cannot be bound to one",
			m->symbol, m->library);
	case CFM_MISS_NO_STUB:
		return snprintf(buf, cap, "its first import is \"%s\" of \"%s\", which has no 68k stub", m->symbol, m->library);
	case CFM_MISS_ABSENT:
		return snprintf(buf, cap, "library \"%s\" is absent: this host serves nothing of it", m->library);
	case CFM_MISS_NONE:
		break;
	}
	return snprintf(buf, cap, "%s", "");
}

/* base, then ": " and the import that was not found, if one is recorded */
static int with_miss(const struct cfm_error *e, const char *base, char *buf, size_t cap)
{
	char miss[256];

	if (e->miss.reason == CFM_MISS_NONE)
		return snprintf(buf, cap, "%s", base);
	cfm_miss_message(&e->miss, miss, sizeof miss);
	return snprintf(buf, cap, "%s: %s", base, miss);
}

int cfm_error_message(const struct cfm_error *e, char *buf, size_t cap)
{
	switch (e->status) {
	case CFM_ERR_PEF:
		return with_miss(e, pef_status_string(e->pef), buf, cap);
	case CFM_ERR_ARCH:
		return snprintf(buf, cap, "CFM-68K fragments are not supported (no 68K emulator)");
	case CFM_ERR_NOT_M68K:
		return snprintf(buf, cap, "this host runs CFM-68K fragments, and the fragment is a PowerPC one");
	case CFM_ERR_M68K_IMPORTS:
		return with_miss(e, "CFM-68K fragments that import symbols are not supported yet", buf, cap);
	case CFM_ERR_NO_MAIN:
		return snprintf(buf, cap, "the fragment has no main symbol");
	case CFM_ERR_INIT:
		return snprintf(buf, cap, "initialization routine failed (error %lld)", (long long)e->value);
	case CFM_ERR_MEMORY:
		return with_miss(e, "out of memory", buf, cap);
	case CFM_ERR_ALIGNMENT:
		return snprintf(buf, cap, "section %u asks for 2^%llu alignment, more than a page",
			(unsigned)e->section, (unsigned long long)e->value);
	case CFM_ERR_TOO_BIG:
		return snprintf(buf, cap, "section %u needs %llu bytes of pages, which cannot fit the 32-bit guest",
			(unsigned)e->section, (unsigned long long)e->value);
	case CFM_ERR_MAP:
		return snprintf(buf, cap, "cannot map %llu bytes for section %u%s%s", (unsigned long long)e->value,
			(unsigned)e->section, e->detail[0] ? ": " : "", e->detail);
	case CFM_ERR_ADDRESS:
		return snprintf(buf, cap, "section %u was mapped at 0x%llx, unaligned or not wholly below 4 GiB",
			(unsigned)e->section, (unsigned long long)e->value);
	case CFM_ERR_PROTECT:
		return snprintf(buf, cap, "cannot set the protection of section %u", (unsigned)e->section);
	case CFM_ERR_PLACEMENT:
		switch (e->placement_why) {
		case CFM_PLACE_NO_DATA:
			return snprintf(buf, cap, "the container has no unpacked or pattern data section to place");
		case CFM_PLACE_SECOND:
			return snprintf(buf, cap, "section %u is a second unpacked or pattern data section: only one can be placed",
				(unsigned)e->section);
		case CFM_PLACE_TOO_BIG:
			return snprintf(buf, cap, "section %u needs %llu bytes, more than the region given for the data section holds",
				(unsigned)e->section, (unsigned long long)e->value);
		case CFM_PLACE_NO_HOST:
			return snprintf(buf, cap, "the region given for the data section has no host pointer (section %u)",
				(unsigned)e->section);
		}
		break;
	default:
		break;
	}
	return snprintf(buf, cap, "%s", cfm_status_string(e->status));
}
